#include "../common/GraphicsDllImports.h"
#include "../common/OpenGLShowcase.h"
#include "../common/ManagedMesaControls.h"
#include "../common/FullscreenEffect.h"
#include "../common/SoftpipeBackgroundRenderer.h"
#include "../tensor-nebula/MesaBackend.h"

#include <dxc/dxcapi.h>
#include <windows.h>
#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <iterator>
#include <filesystem>
#include <memory>
#include <optional>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
constexpr std::string_view svHlsl = R"(
RWTexture2D<float4> Destination : register(u0);
[numthreads(8,8,1)]
void main(uint3 theThread : SV_DispatchThreadID) {
   float2 uv = (float2(theThread.xy) + 0.5f) / float2(1024.0f, 576.0f);
   float distanceFromCenter = length(uv * 2.0f - 1.0f);
   float wave = 0.5f + 0.5f * cos(distanceFromCenter * 36.0f);
   Destination[theThread.xy] = float4(wave, uv.x, uv.y, 1.0f);
})";

constexpr std::string_view svFoundryGL = R"(#version 330 core
in vec2 vUV;
out vec4 FragColor;
uniform vec2 uResolution;
uniform float uTime;
uniform float uComplexity;
uniform float uOrbit;
mat2 turn(float a){return mat2(cos(a),-sin(a),sin(a),cos(a));}
float world(vec3 p){
   p.xz*=turn(uOrbit+.2*uTime);
   p.xy*=turn(.12*uTime);
   p=mod(p+2.6,5.2)-2.6;
   float t=length(vec2(length(p.xy)-1.15,p.z))-.13;
   float wave=sin(12.*atan(p.y,p.x)+uTime)*.045;
   return min(t+wave,length(p)-.35);
}
void main(){
   vec2 uv=(gl_FragCoord.xy-.5*uResolution)/max(uResolution.y,1.);
   vec3 ro=vec3(0.,0.,4.9);
   vec3 rd=normalize(vec3(uv,-1.6));
   vec3 color=vec3(.002,.006,.03);
   float d=0.;
   float hit=0.;
   for(int i=0;i<82;i++){
      vec3 p=ro+rd*d;
      float v=world(p);
      vec3 radiance=.5+.5*cos(vec3(.4,2.0,4.5)+d*.3+uTime*.23);
      color+=exp(-18.*abs(v))*radiance*(.007+.013*uComplexity);
      if(abs(v)<.008){hit=1.;break;}
      d+=max(.025,abs(v)*.70);
      if(d>13.)break;
   }
   if(hit>.5){
      vec3 p=ro+rd*d;
      vec2 e=vec2(.003,0.);
      vec3 n=normalize(vec3(world(p+e.xyy)-world(p-e.xyy),
        world(p+e.yxy)-world(p-e.yxy),world(p+e.yyx)-world(p-e.yyx)));
      float diffuse=.28+.72*abs(dot(n,normalize(vec3(-.7,.5,1.))));
      color+=diffuse*(.5+.5*cos(vec3(.4,2.4,4.5)+d*.35+uTime*.3));
   }
   color=pow(1.-exp(-color*1.5),vec3(.87));
   FragColor=vec4(color,1.);
})";

template<typename T>
struct ComReleaser {
   void operator()(T* const pValue) const noexcept {
      if(pValue) pValue->Release();
   }
};

class DxcModule final {
   HMODULE hModule {};

public:
   explicit DxcModule(std::filesystem::path const& thePath) {
      hModule=LoadLibraryW(thePath.wstring().c_str());
      if(!hModule) throw std::runtime_error {"Managed DXC runtime cannot be loaded"};
   }
   DxcModule(DxcModule const&) = delete;
   DxcModule& operator=(DxcModule const&) = delete;
   ~DxcModule() { if(hModule) FreeLibrary(hModule); }
   [[nodiscard]] FARPROC Address(char const* const szName) const {
      return GetProcAddress(hModule, szName);
   }
};

struct CompilerResult {
   bool bCompiled {};
   std::size_t uBytes {};
   double flMilliseconds {};
   std::string strError;
};

/**
\brief Uses the real managed DXC COM compiler to build a Shader Model 6 compute shader.
\details DXC-generated DXIL is measured but is not passed off as the independent
   OpenGL GLSL program used for screen visualization.
\returns Native compiler success, DXIL object size and compilation duration.
\throw std::runtime_error If the managed runtime cannot be activated.
*/
CompilerResult CompileHlsl() {
   DxcModule const aModule { std::filesystem::path {ADECC_DXC_RUNTIME_DLL} };
   using create_ty=HRESULT (WINAPI*)(REFCLSID, REFIID, LPVOID*);
   create_ty const pCreate=reinterpret_cast<create_ty>(
      aModule.Address("DxcCreateInstance"));
   if(!pCreate) throw std::runtime_error {"Managed DXC export missing"};
   IDxcCompiler3* pCompiler {};
   HRESULT const hCreate=pCreate(CLSID_DxcCompiler, __uuidof(IDxcCompiler3),
      reinterpret_cast<void**>(&pCompiler));
   if(FAILED(hCreate)||!pCompiler)
      throw std::runtime_error {"Unable to create managed IDxcCompiler3"};
   std::unique_ptr<IDxcCompiler3,ComReleaser<IDxcCompiler3>> const theCompiler {pCompiler};
   DxcBuffer const aBuffer {svHlsl.data(),svHlsl.size(),DXC_CP_UTF8};
   wchar_t const* const arrArguments[] {L"-E",L"main",L"-T",L"cs_6_0"};
   IDxcResult* pResult {};
   auto const theStart=std::chrono::steady_clock::now();
   HRESULT const hCompile=theCompiler->Compile(&aBuffer,
      arrArguments,static_cast<UINT32>(std::size(arrArguments)),
      nullptr,__uuidof(IDxcResult),reinterpret_cast<void**>(&pResult));
   std::unique_ptr<IDxcResult,ComReleaser<IDxcResult>> const theResult {pResult};
   CompilerResult aResult;
   aResult.flMilliseconds=std::chrono::duration<double,std::milli>(
      std::chrono::steady_clock::now()-theStart).count();
   if(FAILED(hCompile)||!theResult) {
      aResult.strError="DXC compiler call failed";
      return aResult;
   }
   HRESULT hStatus {};
   if(FAILED(theResult->GetStatus(&hStatus))||FAILED(hStatus)) {
      IDxcBlobUtf8* pErrors {};
      if(SUCCEEDED(theResult->GetOutput(DXC_OUT_ERRORS,__uuidof(IDxcBlobUtf8),
         reinterpret_cast<void**>(&pErrors),nullptr))&&pErrors) {
         std::unique_ptr<IDxcBlobUtf8,ComReleaser<IDxcBlobUtf8>> const aErrors {pErrors};
         aResult.strError.assign(aErrors->GetStringPointer(),aErrors->GetStringLength());
      }
      else aResult.strError="DXC compilation returned an error status";
      return aResult;
   }
   IDxcBlob* pObject {};
   if(FAILED(theResult->GetOutput(DXC_OUT_OBJECT,__uuidof(IDxcBlob),
      reinterpret_cast<void**>(&pObject),nullptr))||!pObject) {
      aResult.strError="DXC did not return DXIL object bytes";
      return aResult;
   }
   std::unique_ptr<IDxcBlob,ComReleaser<IDxcBlob>> const theObject {pObject};
   aResult.uBytes=theObject->GetBufferSize();
   aResult.bCompiled=aResult.uBytes>64;
   return aResult;
}

bool Run(bool const bVerifyGL,
   tensor_nebula::MesaDriver const theDriver,
   tensor_nebula::PreferredAdapter const theAdapter) {
   tensor_nebula::SelectMesaBackend(theDriver,theAdapter);
   OpenGLShowcase aApp("DXC SHADER FOUNDRY / HLSL INTO LIGHT",
      ADECC_MESA_OPENGL_DLL,1500,900);
   bool const bInteractiveSoftpipe=
      theDriver==tensor_nebula::MesaDriver::softpipe && !bVerifyGL;
   std::unique_ptr<FullscreenEffect> pScene;
   std::optional<adecc::graphics::SoftpipeBackgroundRenderer> optSoftware;
   if(bInteractiveSoftpipe)
      optSoftware.emplace(aApp.Window(),svFoundryGL);
   else
      pScene=std::make_unique<FullscreenEffect>(svFoundryGL);
   adecc::graphics::MesaBackendControls aBackendControls(theDriver,theAdapter);
   std::string const strActualRenderer=tensor_nebula::ActualOpenGLRenderer();
   CompilerResult aCompile=CompileHlsl();
   float flComplexity=.8F;
   float flOrbit=.3F;
   auto const theStart=std::chrono::steady_clock::now();
   int iFrames {};
   bool bContinue=true;
   bool bFirstSoftwareFrame=true;
   while(bContinue && aApp.Running()) {
      aApp.BeginFrame();
      if(optSoftware && optSoftware->Poll() && bFirstSoftwareFrame) {
         bFirstSoftwareFrame=false;
         std::println("SHOWCASE|INFO|softpipe-first-frame|completed");
      }
      float const flTime=std::chrono::duration<float>(
         std::chrono::steady_clock::now()-theStart).count();
      ImGui::SetNextWindowPos({0,0});
      ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
      ImGui::Begin("DXC Foundry",nullptr,ImGuiWindowFlags_NoDecoration |
         ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize);
      OpenGLShowcase::Header("DXC SHADER FOUNDRY / THE LANGUAGE OF LIGHT",
         "Real DXC 1.9.2609 Shader Model 6 compiler / independent native OpenGL ray-march stage");
      ImGui::TextColored({.95F,.75F,.45F,1.0F},
         "DXIL compilation is real. The OpenGL visualization is a separately authored GLSL stage.");
      ImGui::Separator();
      ImGui::BeginChild("Compiler",{360,0},true);
      ImGui::TextColored({.39F,.91F,.96F,1.0F},"NATIVE HLSL COMPILER");
      ImGui::Text("Shader Model 6.0 / cs_6_0");
      ImGui::Text("DXC status: %s",aCompile.bCompiled?"PASS":"FAIL");
      ImGui::Text("DXIL object: %zu bytes",aCompile.uBytes);
      ImGui::Text("Compile time: %.2f ms",aCompile.flMilliseconds);
      if(!aCompile.strError.empty())
         ImGui::TextWrapped("%s",aCompile.strError.c_str());
      if(ImGui::Button("Compile again")) aCompile=CompileHlsl();
      ImGui::Separator();
      ImGui::TextColored({.39F,.91F,.96F,1.0F},"GLSL GPU VISUALIZATION");
      ImGui::SliderFloat("Geometry energy",&flComplexity,.2F,1.0F);
      ImGui::SliderFloat("Orbit angle",&flOrbit,-3.14F,3.14F);
      ImGui::Text("GPU average (last 64 passes): %.3f ms",
         optSoftware?optSoftware->AverageMilliseconds():
            pScene->AverageMilliseconds());
      if(aBackendControls.Draw(strActualRenderer))
         bContinue=false;
      ImGui::TextDisabled("F1 About | F11 Fullscreen");
      ImGui::EndChild();
      ImGui::SameLine();
      ImGui::BeginChild("Shader Theater",{0,0},true);
      ImVec2 const aSize=ImGui::GetContentRegionAvail();
      GLuint const uTexture=optSoftware?optSoftware->Texture():
         pScene->Render(
            std::clamp(static_cast<int>(aSize.x),1,1600),
            std::clamp(static_cast<int>(aSize.y),1,900),
            flTime,flComplexity,flOrbit);
      if(uTexture)
         ImGui::Image(static_cast<ImTextureID>(uTexture),aSize,{0,1},{1,0});
      else
         ImGui::TextWrapped("Softpipe: preparing the first 160 x 90 shader frame in a oneTBB worker.");
      ImGui::EndChild();
      ImGui::End();
      adecc::graphics::UpdateGpuCaption(aApp.Window(),
         "DXC Shader Foundry / HLSL Into Light",theDriver,
         optSoftware?optSoftware->AverageMilliseconds():
            pScene->AverageMilliseconds());
      aApp.EndFrame();
      if(optSoftware && bContinue && aApp.Running())
         optSoftware->Queue(flTime,flComplexity,flOrbit);
      if(bVerifyGL&&++iFrames>=12) {
         bool const bPass=aCompile.bCompiled&&pScene->GpuMilliseconds()>0.0;
         std::println("SHOWCASE|CHECK|dxc-glsl-laboratory|{}|DXIL={} GPUms={:.3f}",
            bPass?"PASS":"FAIL",aCompile.uBytes,pScene->GpuMilliseconds());
         return bPass;
      }
   }
   return !bVerifyGL;
}
}

int main(int const iArgc,char const* const* const pszArgv) {
   try {
      tensor_nebula::MesaDriver theDriver=tensor_nebula::MesaDriver::d3d12;
      tensor_nebula::PreferredAdapter theAdapter=
         tensor_nebula::PreferredAdapter::automatic;
      bool bVerify=false;
      bool bVerifyGL=false;
      for(int iArg=1;iArg<iArgc;++iArg) {
         std::string_view const svArg {pszArgv[iArg]};
         if(svArg=="--verify")
            bVerify=true;
         else if(svArg=="--verify-gl")
            bVerifyGL=true;
         else if(svArg.starts_with("--mesa-backend="))
            theDriver=tensor_nebula::ParseMesaBackend(
               svArg.substr(std::string_view{"--mesa-backend="}.size()));
         else if(svArg.starts_with("--mesa-adapter="))
            theAdapter=tensor_nebula::ParseMesaAdapter(
               svArg.substr(std::string_view{"--mesa-adapter="}.size()));
         else
            throw std::invalid_argument {"Unsupported Shader Foundry argument"};
      }
      if(bVerify) {
         CompilerResult const aResult=CompileHlsl();
         std::println("SHOWCASE|CHECK|dxc-dxil-compile|{}|DXIL={} compile_ms={:.3f}",
            aResult.bCompiled?"PASS":"FAIL",aResult.uBytes,aResult.flMilliseconds);
         if(!aResult.strError.empty())
            std::println("SHOWCASE|DIAGNOSTIC|{}",aResult.strError);
         std::println("SHOWCASE|RESULT|{}|DXC Shader Foundry",
            aResult.bCompiled?"PASS":"FAIL");
         return aResult.bCompiled?0:1;
      }
      return Run(bVerifyGL,theDriver,theAdapter)?0:1;
   }
   catch(std::exception const& aError) {
      std::println(stderr,"SHOWCASE|ERROR|{}",aError.what());
      return 2;
   }
}
