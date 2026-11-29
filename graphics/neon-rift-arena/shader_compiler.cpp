// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Native managed DXC consumer, using the Shader Foundry IDxcCompiler3 API.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <dxc/dxcapi.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <format>
#include <memory>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

/**
\brief Releases a native DXC COM interface.
\details Keeps all DXC interfaces independent of ATL, WRL and TAEF.
\tparam T A COM interface with Release().
*/
template<typename T> struct ComReleaser {
   void operator()(T* const pValue) const noexcept {
      if(pValue)
         pValue->Release();
   }
};

/**
\brief Loads the staged, managed DXC compiler runtime.
\details Uses only the DLL beside the tool executable. DLL-load-directory
   search flags allow the same staged directory to resolve its dependent
   BuildEngine-managed SPIRV-Tools and BCC64X runtime modules.
\throw std::runtime_error On missing DLL, missing export or load failure.
*/
class DxcModule final {
   HMODULE hModule {};

public:
   explicit DxcModule(std::filesystem::path const& thePath) {
      if(!std::filesystem::is_regular_file(thePath))
         throw std::runtime_error {std::format(
            "Missing staged BuildEngine compiler DLL: {}",thePath.string())};

      constexpr DWORD uFlags=LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|
         LOAD_LIBRARY_SEARCH_DEFAULT_DIRS;
      hModule=LoadLibraryExW(thePath.c_str(),nullptr,uFlags);
      if(!hModule) {
         DWORD const uError=GetLastError();
         std::println(stderr,
            "SHOWCASE|CHECK|dxc-loader|FAIL|module={}|Win32={}",
            thePath.string(),static_cast<unsigned>(uError));
         std::println(stderr,
            "SHOWCASE|DIAGNOSTIC|Check staged DLL manifest and imported PE "
            "closure; no SDK/PATH fallback is permitted");
         throw std::runtime_error {
            std::format("LoadLibraryExW(dxcompiler.dll) failed: Win32 {}",
               static_cast<unsigned>(uError))};
      }
   }
   DxcModule(DxcModule const&)=delete;
   DxcModule& operator=(DxcModule const&)=delete;
   ~DxcModule() {
      if(hModule)
         FreeLibrary(hModule);
   }

   /**
   \brief Resolves an export from the explicitly loaded compiler.
   \param szName The exact export name.
   \returns The entry point or nullptr.
   */
   [[nodiscard]] FARPROC Address(char const* const szName) const noexcept {
      return GetProcAddress(hModule,szName);
   }
};

/**
\brief Reads the original HLSL source as UTF-8 bytes.
\param thePath Exact source pathname.
\returns Source data with no fabricated terminator.
\throw std::runtime_error If a source file cannot be read.
*/
[[nodiscard]] std::vector<char> ReadSource(
   std::filesystem::path const& thePath) {
   std::ifstream theInput {thePath,std::ios::binary|std::ios::ate};
   if(!theInput)
      throw std::runtime_error {"Cannot open HLSL source: "+thePath.string()};
   std::streampos const theEnd=theInput.tellg();
   if(theEnd<=0)
      throw std::runtime_error {"Empty or invalid HLSL source"};
   std::vector<char> vecBytes(static_cast<std::size_t>(theEnd));
   theInput.seekg(0,std::ios::beg);
   theInput.read(vecBytes.data(),static_cast<std::streamsize>(vecBytes.size()));
   if(!theInput)
      throw std::runtime_error {"HLSL source read was incomplete"};
   return vecBytes;
}

/**
\brief Compiles a named HLSL entry point through managed IDxcCompiler3.
\details Derived from the existing DXC Shader Foundry compiler mechanism;
   never starts dxc.exe or resolves binaries from PATH.
\param pCompiler An already activated DXC compiler.
\param vecSource The original HLSL UTF-8 data.
\param szEntry The HLSL entry point.
\param szProfile The shader model profile.
\param theOutput The exact DXIL output pathname.
\returns Nothing.
\throw std::runtime_error On DXC errors, missing DXIL or incomplete output.
*/
void Compile(IDxcCompiler3* const pCompiler,
   std::vector<char> const& vecSource,
   wchar_t const* const szEntry,wchar_t const* const szProfile,
   std::filesystem::path const& theOutput) {
   DxcBuffer const aBuffer {
      vecSource.data(),vecSource.size(),DXC_CP_UTF8
   };
   std::array<wchar_t const*,4> const arrArguments {
      L"-E",szEntry,L"-T",szProfile
   };

   IDxcResult* pRawResult {};
   HRESULT const hr=pCompiler->Compile(&aBuffer,arrArguments.data(),
      static_cast<UINT32>(arrArguments.size()),
      nullptr,__uuidof(IDxcResult),
      reinterpret_cast<void**>(&pRawResult));
   std::unique_ptr<IDxcResult,ComReleaser<IDxcResult>> const pResult {
      pRawResult
   };
   if(FAILED(hr)||!pResult)
      throw std::runtime_error {std::format(
         "IDxcCompiler3::Compile failed: HRESULT 0x{:08X}",
         static_cast<std::uint32_t>(hr))};

   HRESULT hrStatus {};
   if(FAILED(pResult->GetStatus(&hrStatus)))
      throw std::runtime_error {"DXC GetStatus failed"};

   IDxcBlobUtf8* pRawErrors {};
   if(SUCCEEDED(pResult->GetOutput(DXC_OUT_ERRORS,
      __uuidof(IDxcBlobUtf8),reinterpret_cast<void**>(&pRawErrors),
      nullptr))&&pRawErrors) {
      std::unique_ptr<IDxcBlobUtf8,ComReleaser<IDxcBlobUtf8>>
         pErrors {pRawErrors};
      if(pErrors->GetStringLength()>0)
         std::fprintf(stderr,"%.*s\n",
            static_cast<int>(pErrors->GetStringLength()),
            pErrors->GetStringPointer());
   }
   if(FAILED(hrStatus))
      throw std::runtime_error {std::format(
         "DXC compilation failed: HRESULT 0x{:08X}",
         static_cast<std::uint32_t>(hrStatus))};

   IDxcBlob* pRawObject {};
   if(FAILED(pResult->GetOutput(DXC_OUT_OBJECT,
      __uuidof(IDxcBlob),reinterpret_cast<void**>(&pRawObject),
      nullptr))||!pRawObject)
      throw std::runtime_error {"DXC returned no DXIL object"};
   std::unique_ptr<IDxcBlob,ComReleaser<IDxcBlob>> const pObject {
      pRawObject
   };
   if(pObject->GetBufferSize()<64)
      throw std::runtime_error {"DXC generated a truncated DXIL object"};
   std::ofstream theFile {theOutput,std::ios::binary|std::ios::trunc};
   if(!theFile)
      throw std::runtime_error {"Cannot write DXIL output: "+theOutput.string()};
   theFile.write(static_cast<char const*>(pObject->GetBufferPointer()),
      static_cast<std::streamsize>(pObject->GetBufferSize()));
   theFile.close();
   if(!theFile)
      throw std::runtime_error {"Incomplete DXIL write: "+theOutput.string()};
   std::println("SHOWCASE|CHECK|dxc-compile|PASS|entry={}|bytes={}",
      szEntry==nullptr?"invalid":szProfile==nullptr?"invalid":
      szEntry[0]==L'V'?"VSMain":"PSMain",pObject->GetBufferSize());
}

/**
\brief Builds both Neon Rift shaders with the same DXC module instance.
\param iArgc Argument count.
\param pszArgv Arguments: source, vertex output and pixel output.
\returns Zero only when both DXIL files were actually produced.
\throw No exception escapes.
*/
[[nodiscard]] int Run(int const iArgc,char const* const* const pszArgv) {
   try {
      if(iArgc!=4)
         throw std::invalid_argument {
            "Expected source.hlsl vertex.dxil pixel.dxil"};
      std::array<wchar_t,32768> arrExecutable {};
      DWORD const uLength=GetModuleFileNameW(nullptr,
         arrExecutable.data(),static_cast<DWORD>(arrExecutable.size()));
      if(uLength==0||uLength>=arrExecutable.size())
         throw std::runtime_error {"Cannot resolve native executable path"};
      std::filesystem::path const theDll=
         std::filesystem::path(arrExecutable.data()).parent_path()/
         L"dxcompiler.dll";
      DxcModule const aModule {theDll};

      using CreateInstanceFn=HRESULT (WINAPI*)(REFCLSID,REFIID,LPVOID*);
      CreateInstanceFn const pCreate=reinterpret_cast<CreateInstanceFn>(
         aModule.Address("DxcCreateInstance"));
      if(!pCreate)
         throw std::runtime_error {"Managed DXC export DxcCreateInstance missing"};
      IDxcCompiler3* pRawCompiler {};
      HRESULT const hr=pCreate(CLSID_DxcCompiler,
         __uuidof(IDxcCompiler3),reinterpret_cast<void**>(&pRawCompiler));
      std::unique_ptr<IDxcCompiler3,ComReleaser<IDxcCompiler3>>
         pCompiler {pRawCompiler};
      if(FAILED(hr)||!pCompiler)
         throw std::runtime_error {std::format(
            "DXC compiler activation failed: HRESULT 0x{:08X}",
            static_cast<std::uint32_t>(hr))};

      std::vector<char> const vecSource=ReadSource(pszArgv[1]);
      Compile(pCompiler.get(),vecSource,L"VSMain",L"vs_6_0",pszArgv[2]);
      Compile(pCompiler.get(),vecSource,L"PSMain",L"ps_6_0",pszArgv[3]);
      std::println("SHOWCASE|RESULT|PASS|Neon Rift managed DXC");
      return 0;
   }
   catch(std::exception const& theError) {
      std::println(stderr,"SHOWCASE|ERROR|{}",theError.what());
      std::println(stderr,"SHOWCASE|RESULT|FAIL|Neon Rift managed DXC");
      return 1;
   }
}

} // namespace

int main(int const iArgc,char const* const* const pszArgv) {
   return Run(iArgc,pszArgv);
}
