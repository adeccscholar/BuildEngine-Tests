#include "../common/GraphicsDllImports.h"
#include "../common/OpenGLShowcase.h"
#include "../common/ManagedMesaControls.h"
#include "../common/ManagedMesaWglProbe.h"
#include "../common/NativeWglContextProbe.h"
#include "../common/VulkanLogicalDeviceProbe.h"
#include "../common/VulkanZinkCapabilities.h"
#include "../common/PrismBenchmarkSuite.h"
#if defined(ADECC_PRISM_CLI)
#include "../common/PrismGoogleBenchmark.h"
#endif
#include "../common/VulkanDeviceEvidence.h"
#include "../common/FullscreenEffect.h"
#include "../common/SoftpipeBackgroundRenderer.h"
#include "../tensor-nebula/MesaBackend.h"

#include <DirectXMath.h>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <exception>
#include <fstream>
#include <optional>
#include <format>
#include <print>
#include <ranges>
#include <numeric>
#include <vector>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using tensor_nebula::MesaDriver;
using tensor_nebula::PreferredAdapter;

/**
\brief Persists GUI startup diagnostics when the Windows subsystem hides stdout.
\details Flushes every checkpoint so abrupt driver termination leaves evidence.
\param svMessage Diagnostic event to append.
\returns Nothing.
\throw No exception escapes.
*/
void RecordDiagnostic(std::string_view const svMessage) noexcept {
   try {
      std::ofstream aLog("directx-prism-diagnostic.log", std::ios::app);
      if(aLog)
         aLog << svMessage << '\n' << std::flush;
   }
   catch(...) {
   }
#if defined(ADECC_PRISM_CLI)
   // Real-time CLI diagnostics survive even when the Vulkan driver blocks.
   std::fprintf(stderr,"%.*s\n",static_cast<int>(svMessage.size()),
      svMessage.data());
   std::fflush(stderr);
#endif
}

/**
\brief Captures an unhandled native Windows failure in the GUI process.
\details Records the exception code and faulting module without a debugger.
\param pException Native exception context.
\returns EXCEPTION_CONTINUE_SEARCH to preserve normal Windows crash handling.
\throw No C++ exception intentionally.
*/
LONG WINAPI RecordNativeException(EXCEPTION_POINTERS* const pException) noexcept {
   if(pException == nullptr || pException->ExceptionRecord == nullptr)
      return EXCEPTION_CONTINUE_SEARCH;
   EXCEPTION_RECORD const* const pRecord=pException->ExceptionRecord;
   HMODULE hModule {};
   char szModule[MAX_PATH] {"(unresolved)"};
   if(GetModuleHandleExA(
      GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
      reinterpret_cast<LPCSTR>(pRecord->ExceptionAddress),&hModule)) {
      GetModuleFileNameA(hModule,szModule,MAX_PATH);
   }
   if(std::FILE* const pLog=std::fopen("directx-prism-diagnostic.log","a")) {
      std::fprintf(pLog,
         "SHOWCASE|NATIVE_EXCEPTION|code=0x%08lX|address=%p|module=%s\n",
         static_cast<unsigned long>(pRecord->ExceptionCode),
         pRecord->ExceptionAddress,szModule);
      std::fflush(pLog);
      std::fclose(pLog);
   }
   return EXCEPTION_CONTINUE_SEARCH;
}

#if defined(ADECC_PRISM_CLI)
/**
\brief Executes one bounded, independently terminable CLI graphics test.
\details Vulkan and Mesa driver calls may block synchronously, so a timeout in
   the same GL thread cannot terminate a hung verification. The parent starts
   the same console executable with a private child marker, streams its output
   through the inherited command prompt, and waits with a fixed upper bound.
   Only the isolated child creates the GL context. A timed-out child is
   terminated, and the parent reports the last checkpoint from its file log.
\param bBenchmark True for the longer fixed-workload benchmark run.
\param bProbeVulkan True for the Vulkan ICD-only inventory.
\returns Child exit status, or 124 for a timeout, or 125 for a launcher error.
\throw Nothing intentionally; Win32 launch failures are printed directly.
*/
[[nodiscard]] int SuperviseGpuTest(bool const bBenchmark,
   bool const bProbeVulkan) noexcept {
   std::array<wchar_t,32768> arrExecutable {};
   DWORD const uLength=GetModuleFileNameW(nullptr,arrExecutable.data(),
      static_cast<DWORD>(arrExecutable.size()));
   if(uLength==0 || uLength>=arrExecutable.size()) {
      std::fprintf(stderr,
         "SHOWCASE|SUPERVISOR|FAIL|GetModuleFileNameW error=%lu\n",
         static_cast<unsigned long>(GetLastError()));
      return 125;
   }
   std::wstring const strExecutable {arrExecutable.data(),uLength};
   std::wstring strArguments {GetCommandLineW()};
   strArguments+=L" --isolated-child";
   STARTUPINFOW aStartup {};
   aStartup.cb=sizeof(aStartup);
   PROCESS_INFORMATION aChild {};
   if(!CreateProcessW(strExecutable.c_str(),strArguments.data(),
      nullptr,nullptr,FALSE,0,nullptr,nullptr,&aStartup,&aChild)) {
      std::fprintf(stderr,
         "SHOWCASE|SUPERVISOR|FAIL|CreateProcessW error=%lu\n",
         static_cast<unsigned long>(GetLastError()));
      return 125;
   }
   CloseHandle(aChild.hThread);
   // A separate supervising process can observe a blocked driver operation.
   // Ordinary GL verification gets one minute; the deterministic benchmark
   // has more time for the managed Softpipe reference backend.
   DWORD const uTimeoutMs=bProbeVulkan?30000UL:
      bBenchmark?360000UL:60000UL;
   std::fprintf(stderr,
      "SHOWCASE|SUPERVISOR|START|pid=%lu timeout_ms=%lu\n",
      static_cast<unsigned long>(aChild.dwProcessId),
      static_cast<unsigned long>(uTimeoutMs));
   std::fflush(stderr);
   DWORD const uWait=WaitForSingleObject(aChild.hProcess,uTimeoutMs);
   if(uWait==WAIT_TIMEOUT) {
      std::fprintf(stderr,
         "SHOWCASE|SUPERVISOR|TIMEOUT|pid=%lu timeout_ms=%lu "
         "inspect=directx-prism-diagnostic.log\n",
         static_cast<unsigned long>(aChild.dwProcessId),
         static_cast<unsigned long>(uTimeoutMs));
      std::fflush(stderr);
      // The child has no independent helper subprocesses. A bounded second
      // wait avoids hanging the supervisor on pathological kernel failures.
      if(!TerminateProcess(aChild.hProcess,124UL))
         std::fprintf(stderr,
            "SHOWCASE|SUPERVISOR|TERMINATE_FAIL|error=%lu\n",
            static_cast<unsigned long>(GetLastError()));
      (void)WaitForSingleObject(aChild.hProcess,3000UL);
      CloseHandle(aChild.hProcess);
      RecordDiagnostic(
         "SHOWCASE|SUPERVISOR|TIMEOUT|native operation exceeded deadline");
      return 124;
   }
   if(uWait!=WAIT_OBJECT_0) {
      std::fprintf(stderr,
         "SHOWCASE|SUPERVISOR|WAIT_FAIL|error=%lu\n",
         static_cast<unsigned long>(GetLastError()));
      CloseHandle(aChild.hProcess);
      return 125;
   }
   DWORD uExitCode {};
   if(!GetExitCodeProcess(aChild.hProcess,&uExitCode)) {
      std::fprintf(stderr,
         "SHOWCASE|SUPERVISOR|EXITCODE_FAIL|error=%lu\n",
         static_cast<unsigned long>(GetLastError()));
      CloseHandle(aChild.hProcess);
      return 125;
   }
   CloseHandle(aChild.hProcess);
   std::fprintf(stderr,
      "SHOWCASE|SUPERVISOR|EXIT|status=%lu\n",
      static_cast<unsigned long>(uExitCode));
   std::fflush(stderr);
   return static_cast<int>(uExitCode);
}
#endif

constexpr std::string_view svPrismShader = R"(#version 330 core
in vec2 vUV;
out vec4 FragColor;
uniform vec2 uResolution;
uniform float uTime;
uniform float uComplexity;
uniform float uOrbit;

mat2 rot(float a) { return mat2(cos(a),-sin(a),sin(a),cos(a)); }

float shape(vec3 p) {
   p.xz *= rot(uTime*.09+uOrbit);
   p.xy *= rot(.21*sin(uTime*.16));
   float a=atan(p.y,p.x);
   float r=length(p.xy);
   float torus=length(vec2(r-1.5,p.z))-.22;
   float ribs=sin(a*(9.0+floor(uComplexity*9.0))+uTime*.55)*.065;
   return torus+ribs;
}
vec3 spectrum(float t) {
   return .5+.5*cos(6.28318*(vec3(.05,.35,.70)+t));
}
void main() {
   vec2 uv=(gl_FragCoord.xy-.5*uResolution)/max(uResolution.y,1.);
   vec3 ro=vec3(0.,0.,4.8);
   vec3 rd=normalize(vec3(uv,-1.8));
   vec3 glow=vec3(0.);
   float distanceTravelled=0.;
   float hit=0.;
   float orbitPhase=uTime*.15;
   for(int i=0;i<75;i++) {
      vec3 p=ro+rd*distanceTravelled;
      p.xz*=rot(orbitPhase);
      float d=shape(p);
      float halo=exp(-17.*abs(d));
      glow+=halo*(.007+.012*uComplexity)*spectrum(.25+.09*float(i)+uTime*.07);
      if(abs(d)<.006){hit=1.;break;}
      distanceTravelled+=max(.025,abs(d)*.68);
      if(distanceTravelled>12.)break;
   }
   vec3 col=vec3(.006,.012,.035);
   float stars=pow(max(0.,sin(dot(floor(uv*390.),vec2(127.1,311.7)))*43758.5453-
      floor(sin(dot(floor(uv*390.),vec2(127.1,311.7)))*43758.5453)-.997),2.)*30000.;
   col+=stars*vec3(.3,.5,1.);
   if(hit>.5){
      vec3 p=ro+rd*distanceTravelled;
      p.xz*=rot(orbitPhase);
      vec2 e=vec2(.005,0.);
      vec3 n=normalize(vec3(shape(p+e.xyy)-shape(p-e.xyy),
         shape(p+e.yxy)-shape(p-e.yxy),
         shape(p+e.yyx)-shape(p-e.yyx)));
      float light=.25+.8*max(0.,dot(n,normalize(vec3(-.5,.7,1.))));
      col+=spectrum(.33+distanceTravelled*.12+uTime*.04)*light*1.35;
   }
   col+=glow;
   col=1.-exp(-col*1.3);
   col=pow(max(col,vec3(0.)),vec3(.85));
   FragColor=vec4(col,1.);
})";

/**
\brief Verifies the Windows DXIL validator used by Mesa's D3D12 shader path.
\details Resolves only the application directory and Windows System32, without
   probing PATH, SDK installations, or unrelated development environments.
\returns True if DXIL.dll exports the required factory.
\throw No C++ exception intentionally.
*/
bool InspectDxilValidator() noexcept {
   HMODULE hValidator=LoadLibraryExW(L"DXIL.dll",nullptr,
      LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
   if(!hValidator) {
      RecordDiagnostic(std::format(
         "SHOWCASE|DXIL|FAIL|module=DXIL.dll win32_error={}",GetLastError()));
      return false;
   }
   std::array<wchar_t,MAX_PATH> arrPath {};
   DWORD const uLength=GetModuleFileNameW(
      hValidator,arrPath.data(),static_cast<DWORD>(arrPath.size()));
   bool const bFactory=GetProcAddress(hValidator,"DxcCreateInstance")!=nullptr;
   std::string strPath;
   if(uLength>0 && uLength<arrPath.size()) {
      int const iSize=WideCharToMultiByte(CP_UTF8,0,arrPath.data(),
         static_cast<int>(uLength),nullptr,0,nullptr,nullptr);
      if(iSize>0) {
         strPath.resize(static_cast<std::size_t>(iSize));
         WideCharToMultiByte(CP_UTF8,0,arrPath.data(),
            static_cast<int>(uLength),strPath.data(),iSize,nullptr,nullptr);
      }
   }
   RecordDiagnostic(std::format(
      "SHOWCASE|DXIL|{}|module={} factory={}",
      bFactory?"AVAILABLE":"INVALID",
      strPath.empty()?"(unavailable)":strPath,
      bFactory?"DxcCreateInstance":"missing"));
   FreeLibrary(hValidator);
   return bFactory;
}

/**
\brief Runs a bounded GPU execution probe without drawing the ImGui interface.
\details Distinguishes a basic D3D12 command submission failure from a shader
   execution failure. The original raymarching shader remains unchanged.
\param theDriver Selected Mesa driver.
\param theAdapter Requested hardware adapter.
\returns True if the probe, readback and adapter validation pass.
\throw std::exception If native OpenGL initialization fails.
*/
bool ProbeGpu(MesaDriver const theDriver, PreferredAdapter const theAdapter) {
   SetUnhandledExceptionFilter(&RecordNativeException);
   RecordDiagnostic("SHOWCASE|PROBE|mesa-select|begin");
   tensor_nebula::SelectMesaBackend(theDriver,theAdapter);
   RecordDiagnostic("SHOWCASE|PROBE|mesa-select|ok");
   RecordDiagnostic("SHOWCASE|PROBE|context-start");
   std::optional<adecc::graphics::ManagedMesaWglProbe> theMesaProbe;
   std::string strOpenGLPath=ADECC_MESA_OPENGL_DLL;
   if(theDriver==MesaDriver::zink) {
      RecordDiagnostic("SHOWCASE|PROBE|native-mesa-dll-preflight|begin");
      theMesaProbe.emplace(&RecordDiagnostic);
      strOpenGLPath=theMesaProbe->OpenGLPathUTF8();
      RecordDiagnostic("SHOWCASE|PROBE|native-mesa-dll-preflight|ok");
   }
   OpenGLShowcase aApp("DIRECTX PRISM / GPU PROBE",
      strOpenGLPath,160,120,&RecordDiagnostic);
   RecordDiagnostic("SHOWCASE|PROBE|context-complete");
   std::string const strRenderer=tensor_nebula::ActualOpenGLRenderer();
   RecordDiagnostic(std::format("SHOWCASE|PROBE|renderer|{}",strRenderer));
   bool bZinkDeviceMatched=theDriver!=MesaDriver::zink;
   if(theDriver==MesaDriver::zink) {
      std::vector<adecc::graphics::VulkanDeviceEvidence> const vecDevices=
         adecc::graphics::EnumerateManagedVulkanDevices();
      for(adecc::graphics::VulkanDeviceEvidence const& theDevice : vecDevices)
         RecordDiagnostic(std::format(
            "SHOWCASE|PROBE|vulkan-device|name={} vendor=0x{:04X} device=0x{:04X} hardware={}",
            theDevice.strName,theDevice.uVendorId,theDevice.uDeviceId,
            theDevice.IsHardware()?"true":"false"));
      bZinkDeviceMatched=adecc::graphics::VulkanRendererMatchesDevice(
         strRenderer,vecDevices);
      RecordDiagnostic(std::format(
         "SHOWCASE|CHECK|zink-renderer-device|{}",
         bZinkDeviceMatched?"PASS":"FAIL"));
   }
   if(theDriver==MesaDriver::d3d12 && !InspectDxilValidator()) {
      RecordDiagnostic("SHOWCASE|RESULT|FAIL|Mesa DXIL validator unavailable");
      return false;
   }

   // A clear uses the GPU without the original scene or the ImGui draw loop.
   glBindFramebuffer(GL_FRAMEBUFFER,0);
   glClearColor(0.0F,0.0F,0.0F,1.0F);
   glClear(GL_COLOR_BUFFER_BIT);
   RecordDiagnostic("SHOWCASE|PROBE|clear-finish-start");
   glFinish();
   GLenum const eClearError=glGetError();
   RecordDiagnostic(std::format("SHOWCASE|PROBE|clear-finish-complete|gl_error=0x{:04X}",
      static_cast<unsigned int>(eClearError)));

   constexpr std::string_view svProbeShader=R"(#version 330 core
out vec4 FragColor;
void main() {
   FragColor=vec4(0.25,0.50,0.75,1.0);
})";
   RecordDiagnostic("SHOWCASE|PROBE|timer-query=disabled");
   FullscreenEffect aScene(svProbeShader,false);
   RecordDiagnostic("SHOWCASE|PROBE|simple-draw-start");
   GLuint const uTexture=aScene.Render(16,16,0.0F,0.0F,0.0F);
   GLenum const eSubmissionError=glGetError();
   RecordDiagnostic(std::format(
      "SHOWCASE|PROBE|simple-draw-submitted|gl_error=0x{:04X}",
      static_cast<unsigned int>(eSubmissionError)));
   RecordDiagnostic("SHOWCASE|PROBE|simple-draw-finish-start");
   glFinish();
   GLenum const eDrawError=glGetError();
   RecordDiagnostic(std::format("SHOWCASE|PROBE|simple-draw-finish-complete|gl_error=0x{:04X}",
      static_cast<unsigned int>(eDrawError)));

   // Verify actual RGBA8 output, not just the absence of a GL error.
   std::array<GLubyte,16*16*4> arrPixels {};
   glBindTexture(GL_TEXTURE_2D,uTexture);
   RecordDiagnostic("SHOWCASE|PROBE|readback-start");
   glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,arrPixels.data());
   GLenum const eReadbackError=glGetError();
   bool const bPixels=
      arrPixels[0]>=61 && arrPixels[0]<=67 &&
      arrPixels[1]>=125 && arrPixels[1]<=131 &&
      arrPixels[2]>=188 && arrPixels[2]<=194 &&
      arrPixels[3]==255;
   RecordDiagnostic(std::format(
      "SHOWCASE|PROBE|readback-complete|rgba={},{},{},{}|gl_error=0x{:04X}",
      arrPixels[0],arrPixels[1],arrPixels[2],arrPixels[3],
      static_cast<unsigned int>(eReadbackError)));

   std::string strRendererLower=strRenderer;
   std::ranges::transform(strRendererLower,strRendererLower.begin(),
      [](unsigned char const uChar)->char {
         return static_cast<char>(std::tolower(uChar));
      });
   bool const bSoftwareRenderer=
      strRendererLower.find("softpipe")!=std::string::npos ||
      strRendererLower.find("llvmpipe")!=std::string::npos ||
      strRendererLower.find("warp")!=std::string::npos;
   bool const bBackend=theDriver==MesaDriver::softpipe ||
      (!bSoftwareRenderer &&
         ((theDriver==MesaDriver::d3d12 &&
           strRendererLower.find("d3d12")!=std::string::npos) ||
          (theDriver==MesaDriver::zink &&
           strRendererLower.find("zink")!=std::string::npos)));
   bool const bAdapterMatched=theDriver!=MesaDriver::d3d12 ||
      theAdapter==PreferredAdapter::automatic ||
      (theAdapter==PreferredAdapter::nvidia &&
       strRendererLower.find("nvidia")!=std::string::npos) ||
      (theAdapter==PreferredAdapter::intel &&
       strRendererLower.find("intel")!=std::string::npos);
   bool const bGpuPass=eClearError==GL_NO_ERROR &&
      eSubmissionError==GL_NO_ERROR && eDrawError==GL_NO_ERROR &&
      eReadbackError==GL_NO_ERROR && bPixels;
   RecordDiagnostic(std::format("SHOWCASE|CHECK|gpu-execution|{}",
      bGpuPass?"PASS":"FAIL"));
   RecordDiagnostic(std::format("SHOWCASE|CHECK|mesa-adapter|{}|requested={}",
      bBackend&&bAdapterMatched?"PASS":"FAIL",
      tensor_nebula::arrAdapters.at(static_cast<std::size_t>(theAdapter))));
   bool const bPassed=bGpuPass && bBackend && bAdapterMatched &&
      bZinkDeviceMatched;
   RecordDiagnostic(std::format("SHOWCASE|RESULT|{}|DirectX Prism GPU probe",
      bPassed?"PASS":"FAIL"));
   return bPassed;
}

/**
\brief Verifies installed DirectXMath vector and matrix operations without a GPU.
\details Uses actual library functions and analytical identity checks.
\returns True when the native C++23 SIMD/matrix consumer behaves as expected.
\throw None.
*/
bool VerifyMath() {
   using namespace DirectX;
   XMVECTOR const theVector=XMVectorSet(2.0F,0.0F,0.0F,1.0F);
   XMMATRIX const theRotation=XMMatrixRotationZ(XM_PIDIV2);
   XMVECTOR const theTransformed=XMVector3TransformCoord(theVector,theRotation);
   XMFLOAT3 thePosition {};
   XMStoreFloat3(&thePosition,theTransformed);
   bool const bRotation=std::abs(thePosition.x)<.0002F &&
      std::abs(thePosition.y-2.0F)<.0002F;
   XMMATRIX const theInverse=XMMatrixInverse(nullptr,theRotation);
   XMVECTOR const theRecovered=XMVector3TransformCoord(theTransformed,theInverse);
   XMFLOAT3 theOriginal {};
   XMStoreFloat3(&theOriginal,theRecovered);
   bool const bRoundTrip=std::abs(theOriginal.x-2.0F)<.0002F &&
      std::abs(theOriginal.y)<.0002F;
   std::println("SHOWCASE|CHECK|directxmath-rotation|{}|quarter-turn matrix",
      bRotation?"PASS":"FAIL");
   std::println("SHOWCASE|CHECK|directxmath-inverse|{}|matrix roundtrip",
      bRoundTrip?"PASS":"FAIL");
   adecc::graphics::GpuRollingAverage aAverage;
   for(int iValue=1;iValue<=64;++iValue)
      aAverage.Add(static_cast<double>(iValue));
   bool const bFirstMean=std::abs(aAverage.MeanMilliseconds()-32.5)<1e-12;
   aAverage.Add(65.0);
   bool const bRolling=std::abs(aAverage.MeanMilliseconds()-33.5)<1e-12 &&
      aAverage.Count()==64;
   aAverage.Reset();
   bool const bReset=aAverage.Count()==0 &&
      aAverage.MeanMilliseconds()==0.0;
   std::println("SHOWCASE|CHECK|gpu-rolling-average|{}|window=64 reset={}",
      bFirstMean&&bRolling&&bReset?"PASS":"FAIL",bReset);
   bool const bAll=bRotation&&bRoundTrip&&bFirstMean&&bRolling&&bReset;
   std::println("SHOWCASE|RESULT|{}|DirectX Prism native mathematics",
      bAll?"PASS":"FAIL");
   return bAll;
}

/**
\brief Runs the interactive offscreen GLSL visualization with explicit Mesa choice.
\details The Microsoft library computes camera-orientation evidence, while the
   actual GPU stage is native OpenGL, not DXC-generated or Direct3D 12 code.
\param theDriver Requested Gallium driver.
\param theAdapter Requested GPU adapter.
\param bVerifyGL Whether to execute bounded desktop GPU verification instead of UI.
\returns True on successful application/verification completion.
\throw std::exception On failed native runtime initialization.
*/
bool Run(MesaDriver const theDriver, PreferredAdapter const theAdapter,
   bool const bVerifyGL, bool const bBenchmark) {
   RecordDiagnostic(std::format("SHOWCASE|REQUEST|driver={} adapter={} verify_gl={} benchmark={}",
      tensor_nebula::arrMesaDrivers.at(static_cast<std::size_t>(theDriver)),
      tensor_nebula::arrAdapters.at(static_cast<std::size_t>(theAdapter)),
      bVerifyGL, bBenchmark));
   RecordDiagnostic("SHOWCASE|STAGE|Mesa backend selection begins");
   tensor_nebula::SelectMesaBackend(theDriver,theAdapter);
   RecordDiagnostic("SHOWCASE|STAGE|Mesa environment configured");
   RecordDiagnostic("SHOWCASE|STAGE|OpenGL context initialization begins");
   std::optional<adecc::graphics::ManagedMesaWglProbe> theMesaProbe;
   std::string strOpenGLPath=ADECC_MESA_OPENGL_DLL;
   if(theDriver==MesaDriver::zink) {
      RecordDiagnostic("SHOWCASE|STAGE|native-mesa-dll-preflight|begin");
      theMesaProbe.emplace(&RecordDiagnostic);
      strOpenGLPath=theMesaProbe->OpenGLPathUTF8();
      RecordDiagnostic("SHOWCASE|STAGE|native-mesa-dll-preflight|ok");
   }
   // Fixed-workload verification and benchmarks retain their original path.
   // Interactive Softpipe uses a low-resolution background GL worker.
   bool const bBounded=bVerifyGL||bBenchmark;
   bool const bBackgroundSoftpipe=theDriver==MesaDriver::softpipe &&
      !bVerifyGL && !bBenchmark;
   OpenGLShowcase aApp("DIRECTX PRISM / LIVING GEOMETRY",
      strOpenGLPath, bBounded ? 900 : 1500,
      bBounded ? 600 : 890,&RecordDiagnostic);
   RecordDiagnostic("SHOWCASE|STAGE|OpenGL context initialized");
   RecordDiagnostic("SHOWCASE|STAGE|GLSL shader compilation begins");
   std::unique_ptr<FullscreenEffect> pScene;
   std::optional<adecc::graphics::SoftpipeBackgroundRenderer> theSoftpipe;
   if(bBackgroundSoftpipe) {
      RecordDiagnostic("SHOWCASE|SOFTPIPE|background-init|begin");
      theSoftpipe.emplace(aApp.Window(),svPrismShader);
      RecordDiagnostic("SHOWCASE|SOFTPIPE|background-init|ok|resolution=160x90|scheduler=oneTBB");
   }
   else {
      pScene=std::make_unique<FullscreenEffect>(svPrismShader,true,!bBenchmark);
   }
   RecordDiagnostic("SHOWCASE|STAGE|GLSL shader initialized-or-deferred");
   std::string const strRenderer=tensor_nebula::ActualOpenGLRenderer();
   std::println("SHOWCASE|RENDERER|{}",strRenderer);
   RecordDiagnostic(std::format("SHOWCASE|RENDERER|{}",strRenderer));
   std::string strRendererLower=strRenderer;
   std::ranges::transform(strRendererLower,strRendererLower.begin(),
      [](unsigned char const uChar) -> char {
         return static_cast<char>(std::tolower(uChar));
      });
   bool const bD3D12Renderer=strRendererLower.find("d3d12")!=std::string::npos;
   bool const bZinkRenderer=strRendererLower.find("zink")!=std::string::npos;
   bool const bSoftwareRenderer=
      strRendererLower.find("softpipe")!=std::string::npos ||
      strRendererLower.find("llvmpipe")!=std::string::npos ||
      strRendererLower.find("software rasterizer")!=std::string::npos ||
      strRendererLower.find("warp")!=std::string::npos;
   bool bZinkDeviceMatched=theDriver!=MesaDriver::zink;
   if(theDriver==MesaDriver::zink) {
      std::vector<adecc::graphics::VulkanDeviceEvidence> const vecDevices=
         adecc::graphics::EnumerateManagedVulkanDevices();
      adecc::graphics::ReportVulkanDevices(vecDevices);
      for(adecc::graphics::VulkanDeviceEvidence const& theDevice:vecDevices)
         RecordDiagnostic(std::format(
            "SHOWCASE|VULKAN|DEVICE|name={} vendor=0x{:04X} device=0x{:04X} "
            "type={} api={}.{}.{} hardware={}",
            theDevice.strName,theDevice.uVendorId,theDevice.uDeviceId,
            static_cast<int>(theDevice.theType),
            VK_API_VERSION_MAJOR(theDevice.uApiVersion),
            VK_API_VERSION_MINOR(theDevice.uApiVersion),
            VK_API_VERSION_PATCH(theDevice.uApiVersion),
            theDevice.IsHardware()?"true":"false"));
      bZinkDeviceMatched=adecc::graphics::VulkanRendererMatchesDevice(
         strRenderer,vecDevices);
      std::string const strDeviceMatch=std::format(
         "SHOWCASE|VULKAN|RENDERER_DEVICE_MATCH|{}|renderer={}",
         bZinkDeviceMatched?"PASS":"FAIL",strRenderer);
      std::println("{}",strDeviceMatch);
      RecordDiagnostic(strDeviceMatch);
   }
   bool const bAdapterMatched=theDriver!=MesaDriver::d3d12 ||
      theAdapter==PreferredAdapter::automatic ||
      (theAdapter==PreferredAdapter::nvidia &&
         strRendererLower.find("nvidia")!=std::string::npos) ||
      (theAdapter==PreferredAdapter::intel &&
         strRendererLower.find("intel")!=std::string::npos);
   RecordDiagnostic(std::format(
      "SHOWCASE|ADAPTER|{}|requested={} actual={}",
      bAdapterMatched?"MATCH":"MISMATCH",
      tensor_nebula::arrAdapters.at(static_cast<std::size_t>(theAdapter)),
      strRenderer));
   float flComplexity=.65F;
   float flOrbit=.55F;
   bool bAnimate=true;
   bool bContinue=true;
   auto const theStart=std::chrono::steady_clock::now();
   int iFrames {};
   adecc::graphics::MesaBackendControls aBackendControls(theDriver,theAdapter);
   std::vector<double> vecGpuSamples;
   std::uint64_t uLastSample {};
   std::chrono::steady_clock::time_point theMeasuredStart {};
   bool bMeasurementsStarted=false;
   bool bFirstSoftpipeFrame=true;
   std::optional<bool> optMathVerified;
   constexpr int iBenchmarkWarmupFrames=30;
   constexpr std::size_t uBenchmarkSamples=200;
   constexpr int iBenchmarkMaximumFrames=2400;
   if(bBenchmark) {
      RecordDiagnostic("SHOWCASE|BENCHMARK|VSync|disable-requested");
      int const iSwapResult=SDL_GL_SetSwapInterval(0);
      RecordDiagnostic(std::format("SHOWCASE|BENCHMARK|VSync|result={} error={}",
         iSwapResult,SDL_GetError()));
      if(iSwapResult!=0)
         throw std::runtime_error {"Unable to disable VSync for comparable benchmarks"};
      vecGpuSamples.reserve(uBenchmarkSamples);
      std::string const strConfiguration=std::format(
         "SHOWCASE|BENCHMARK|CONFIG|resolution=640x360 warmup_frames={} "
         "required_samples={} max_frames={} complexity=0.65 phase=0.0",
         iBenchmarkWarmupFrames,uBenchmarkSamples,iBenchmarkMaximumFrames);
      std::println("{}",strConfiguration);
      RecordDiagnostic(strConfiguration);
   }

   while(bContinue && aApp.Running()) {
      bool const bTraceFrame=(bVerifyGL||bBenchmark) &&
         (iFrames==0 || iFrames==1 || iFrames==9 || iFrames==29 ||
            (bBenchmark && iFrames>=30 && iFrames%200==0));
      if(bTraceFrame)
         RecordDiagnostic(std::format("SHOWCASE|FRAME|{}|begin",iFrames+1));
      aApp.BeginFrame();
      if(theSoftpipe && theSoftpipe->Poll() && bFirstSoftpipeFrame) {
         RecordDiagnostic("SHOWCASE|SOFTPIPE|first-frame|ready|resolution=160x90");
         bFirstSoftpipeFrame=false;
      }
      if(bTraceFrame)
         RecordDiagnostic(std::format("SHOWCASE|FRAME|{}|begin-frame-ok",iFrames+1));
      float const flTime=bBenchmark?0.0F:std::chrono::duration<float>(
         std::chrono::steady_clock::now()-theStart).count();
      ImGui::SetNextWindowPos({0,0});
      ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
      ImGui::Begin("DirectX Prism",nullptr,ImGuiWindowFlags_NoDecoration |
         ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize);
      OpenGLShowcase::Header("DIRECTX PRISM / LIVING GEOMETRY",
         "Microsoft DirectXMath 3.21 / managed Mesa OpenGL 3.3 / GPU timer queries");
      ImGui::TextColored({.96F,.73F,.43F,1.0F},
         "A mathematical light cathedral: 3D torus ray marching, spectral glow and live GPU evidence.");
      ImGui::Separator();
      ImGui::BeginChild("Controls",{330,0},true);
      ImGui::TextColored({.39F,.9F,.96F,1.0F},"PHYSICS / GEOMETRY");
      if(bBenchmark) ImGui::BeginDisabled();
      ImGui::SliderFloat("Lattice complexity",&flComplexity,.15F,1.0F);
      ImGui::SliderFloat("DirectXMath orbit",&flOrbit,-3.14F,3.14F);
      ImGui::Checkbox("Animated light field",&bAnimate);
      if(bBenchmark) ImGui::EndDisabled();
      if(!bAnimate) flComplexity=std::clamp(flComplexity,.15F,1.0F);
      ImGui::Separator();
      ImGui::TextColored({.39F,.9F,.96F,1.0F},"RENDERER / MEASUREMENTS");
      ImGui::TextWrapped("%s",strRenderer.c_str());
      if(theDriver==MesaDriver::zink)
         ImGui::Text("Vulkan ICD device match: %s",
            bZinkDeviceMatched?"CONFIRMED":"NOT CONFIRMED");
      ImGui::Text("GL pass average (last 64): %.3f ms",
         theSoftpipe?theSoftpipe->AverageMilliseconds():pScene->AverageMilliseconds());
      ImGui::TextDisabled("GPU time is deferred; no synchronous query stall.");
      if(aBackendControls.Draw(strRenderer))
         bContinue=false;
      ImGui::Separator();
      if(ImGui::Button("Verify DirectXMath")) {
         optMathVerified=VerifyMath();
         RecordDiagnostic(std::format(
            "SHOWCASE|GUI_MATH|{}|rotation inverse rolling-average",
            *optMathVerified?"PASS":"FAIL"));
      }
      if(optMathVerified.has_value()) {
         ImGui::TextColored(*optMathVerified?
            ImVec4 {0.35F,0.91F,0.48F,1.0F}:
            ImVec4 {0.98F,0.38F,0.32F,1.0F},
            "DirectXMath verification: %s",*optMathVerified?"PASS":"FAIL");
      }
      ImGui::TextWrapped(
         "DirectXMath transforms and GLSL visualization are separate paths. "
         "Mesa D3D12 must report a real hardware renderer to claim acceleration.");
      ImGui::TextDisabled("F1 About  |  F11 Fullscreen");
      ImGui::EndChild();
      ImGui::SameLine();
      ImGui::BeginChild("GPU Scene",{0,0},true);
      ImVec2 const aAvailable=ImGui::GetContentRegionAvail();
      int const iWidth=std::clamp(static_cast<int>(aAvailable.x),1,1600);
      int const iHeight=std::clamp(static_cast<int>(aAvailable.y),1,900);
      DirectX::XMFLOAT3 aCamera {};
      DirectX::XMStoreFloat3(&aCamera,
         DirectX::XMVector3TransformNormal(
            DirectX::XMVectorSet(1.0F,0.0F,0.0F,0.0F),
            DirectX::XMMatrixRotationY(flOrbit)));
      float const flMathOrbit=std::atan2(-aCamera.z,aCamera.x);
      int const iRenderWidth=bBenchmark?640:
         bVerifyGL?std::min(iWidth,640):iWidth;
      int const iRenderHeight=bBenchmark?360:
         bVerifyGL?std::min(iHeight,360):iHeight;
      GLuint uTexture {};
      if(theSoftpipe) {
         uTexture=theSoftpipe->Texture();
      }
      else {
         if(bTraceFrame)
            RecordDiagnostic(std::format("SHOWCASE|FRAME|{}|render-start|{}x{}",
               iFrames+1,iRenderWidth,iRenderHeight));
         uTexture=pScene->Render(iRenderWidth,iRenderHeight,
            bAnimate?flTime:0.0F,flComplexity,flMathOrbit);
         if(bTraceFrame)
            RecordDiagnostic(std::format("SHOWCASE|FRAME|{}|render-complete",iFrames+1));
      }
      if(bVerifyGL && iFrames==0) {
         RecordDiagnostic("SHOWCASE|GPU_SYNC|glFinish-start");
         glFinish();
         RecordDiagnostic(std::format("SHOWCASE|GPU_SYNC|glFinish-complete|gl_error=0x{:04X}",
            glGetError()));
      }
      if(uTexture) {
         ImGui::Image(static_cast<ImTextureID>(uTexture),aAvailable,{0,1},{1,0});
      }
      else {
         ImGui::TextWrapped(
            "Softpipe CPU reference: preparing the first 160 x 90 "
            "ray-marched image in a background oneTBB task.");
         ImGui::TextDisabled("SDL controls remain active while software rendering runs.");
      }
      ImGui::EndChild();
      ImGui::End();
      if(bTraceFrame)
         RecordDiagnostic(std::format("SHOWCASE|FRAME|{}|swap-start",iFrames+1));
      adecc::graphics::UpdateGpuCaption(aApp.Window(),
         "DirectX Prism / Living Geometry",theDriver,
         theSoftpipe?theSoftpipe->AverageMilliseconds():pScene->AverageMilliseconds());
      aApp.EndFrame(bTraceFrame ? +[](std::string_view const svStage) {
         RecordDiagnostic(svStage);
      } : nullptr);
      if(bTraceFrame)
         RecordDiagnostic(std::format("SHOWCASE|FRAME|{}|swap-complete",iFrames+1));
      // Present the interface before starting slow software ray marching.
      if(theSoftpipe && bContinue && aApp.Running())
         theSoftpipe->Queue(bAnimate?flTime:0.0F,flComplexity,flMathOrbit);
      ++iFrames;
      if(bBenchmark && iFrames==iBenchmarkWarmupFrames) {
         pScene->StartMeasurement();
         theMeasuredStart=std::chrono::steady_clock::now();
         bMeasurementsStarted=true;
         RecordDiagnostic("SHOWCASE|BENCHMARK|WARMUP|complete|measurements-reset");
      }
      if(bBenchmark && iFrames>iBenchmarkWarmupFrames &&
         pScene->CompletedSamples()!=uLastSample) {
         uLastSample=pScene->CompletedSamples();
         if(pScene->GpuMilliseconds()>0.0)
            vecGpuSamples.push_back(pScene->GpuMilliseconds());
      }
      if(bBenchmark && (vecGpuSamples.size()>=uBenchmarkSamples ||
         iFrames>=iBenchmarkMaximumFrames)) {
         std::ranges::sort(vecGpuSamples);
         bool const bEnough=vecGpuSamples.size()>=uBenchmarkSamples;
         std::size_t const uCount=vecGpuSamples.size();
         double const flMedian=uCount==0?0.0:uCount%2?
            vecGpuSamples[uCount/2]:
            0.5*(vecGpuSamples[uCount/2-1]+vecGpuSamples[uCount/2]);
         double const flP95=uCount==0?0.0:
            vecGpuSamples[static_cast<std::size_t>(
               std::ceil(0.95*static_cast<double>(uCount)))-1];
         bool const bBackendConfirmed=(theDriver==MesaDriver::softpipe) ||
            (!bSoftwareRenderer && bAdapterMatched && bZinkDeviceMatched &&
               ((theDriver==MesaDriver::d3d12 && bD3D12Renderer) ||
                (theDriver==MesaDriver::zink && bZinkRenderer)));
         double const flMean=uCount==0?0.0:
            std::accumulate(vecGpuSamples.begin(),vecGpuSamples.end(),0.0)/
               static_cast<double>(uCount);
         double const flMin=uCount==0?0.0:vecGpuSamples.front();
         double const flMax=uCount==0?0.0:vecGpuSamples.back();
         double const flWallSeconds=bMeasurementsStarted?
            std::chrono::duration<double>(
               std::chrono::steady_clock::now()-theMeasuredStart).count():0.0;
         int const iMeasuredFrames=std::max(0,iFrames-iBenchmarkWarmupFrames);
         double const flFps=flWallSeconds>0.0?
            static_cast<double>(iMeasuredFrames)/flWallSeconds:0.0;
         bool const bPassed=bEnough&&bBackendConfirmed&&flWallSeconds>0.0;
         std::string const strResult=std::format(
            "SHOWCASE|BENCHMARK|{}|backend={}|resolution=640x360"
            "|warmup_frames={}|samples={}|mean_ms={:.6f}|median_ms={:.6f}"
            "|p95_ms={:.6f}|min_ms={:.6f}|max_ms={:.6f}"
            "|wall_seconds={:.6f}|frames={}|fps={:.3f}"
            "|vulkan_device_match={}|renderer={}",
            bPassed?"PASS":"FAIL",
            theDriver==MesaDriver::zink?"zink":theDriver==MesaDriver::d3d12?"d3d12":"softpipe",
            iBenchmarkWarmupFrames,uCount,flMean,flMedian,flP95,
            flMin,flMax,flWallSeconds,iMeasuredFrames,flFps,
            theDriver==MesaDriver::zink?
               (bZinkDeviceMatched?"true":"false"):"not-applicable",
            strRenderer);
         std::println("{}",strResult);
         RecordDiagnostic(strResult);
         std::println("SHOWCASE|RESULT|{}|DirectX Prism matched GPU-pass benchmark",
            bPassed?"PASS":"FAIL");
         return bPassed;
      }
      if(bVerifyGL&&iFrames>=30) {
         bool const bBackend=(theDriver==MesaDriver::softpipe) ||
            (!bSoftwareRenderer && bAdapterMatched &&
               ((theDriver==MesaDriver::d3d12 && bD3D12Renderer) ||
                (theDriver==MesaDriver::zink && bZinkRenderer &&
                  bZinkDeviceMatched)));
         bool const bValid=pScene->CompletedSamples()>0 &&
            strRenderer.find("unavailable")==std::string::npos && bBackend;
         std::println("SHOWCASE|CHECK|prism-opengl|{}|{} GPU ms={:.3f}",
            bValid?"PASS":"FAIL",strRenderer,pScene->GpuMilliseconds());
         RecordDiagnostic(std::format("SHOWCASE|CHECK|prism-opengl|{}|{} GPU ms={:.3f}",
            bValid?"PASS":"FAIL",strRenderer,pScene->GpuMilliseconds()));
         return bValid;
      }
   }
   return !bVerifyGL;
}
}

int main(int const iArgc,char const* const* const pszArgv) {
   try {
      {
         std::ofstream aLog("directx-prism-diagnostic.log", std::ios::trunc);
         if(aLog)
            aLog << "SHOWCASE|START|DirectX Prism\n" << std::flush;
      }
      SetUnhandledExceptionFilter(&RecordNativeException);
      RecordDiagnostic("SHOWCASE|STARTUP|native-exception-filter|installed");
      MesaDriver theDriver=MesaDriver::d3d12;
      PreferredAdapter theAdapter=PreferredAdapter::automatic;
      bool bVerify=false;
      bool bVerifyGL=false;
      bool bBenchmark=false;
      bool bProbeGpu=false;
      bool bProbeVulkan=false;
      bool bProbeNativeWgl=false;
      bool bProbeVulkanDevice=false;
      bool bProbeZinkCapabilities=false;
      std::string_view svZinkCapabilityVendor;
      std::string_view svVulkanVendor;
      std::string_view svZinkIcd;
      bool bIsolatedChild=false;
      bool bBenchmarkSuite=false;
      unsigned uSuiteTrials=1;
      std::string_view svBenchmarkProfile="quick";
      std::string_view svBenchmarkCases="all";
      for(int i=1;i<iArgc;++i) {
         std::string_view const svArg {pszArgv[i]};
         if(svArg=="--verify") bVerify=true;
         else if(svArg=="--verify-gl") bVerifyGL=true;
         else if(svArg=="--probe-gpu") bProbeGpu=true;
         else if(svArg=="--probe-vulkan") bProbeVulkan=true;
         else if(svArg.starts_with("--probe-zink-capabilities=")) {
            bProbeZinkCapabilities=true;
            svZinkCapabilityVendor=svArg.substr(
               std::string_view{"--probe-zink-capabilities="}.size());
         }
         else if(svArg=="--probe-wgl-native") bProbeNativeWgl=true;
         else if(svArg.starts_with("--zink-icd="))
            svZinkIcd=svArg.substr(std::string_view{"--zink-icd="}.size());
         else if(svArg.starts_with("--probe-vulkan-device=")) {
            bProbeVulkanDevice=true;
            svVulkanVendor=svArg.substr(std::string_view{"--probe-vulkan-device="}.size());
         }
         else if(svArg=="--isolated-child") bIsolatedChild=true;
         else if(svArg=="--benchmark-gl") bBenchmark=true;
         else if(svArg=="--benchmark-suite") bBenchmarkSuite=true;
         else if(svArg.starts_with("--benchmark-cases="))
            svBenchmarkCases=svArg.substr(
               std::string_view{"--benchmark-cases="}.size());
         else if(svArg.starts_with("--benchmark-profile="))
            svBenchmarkProfile=svArg.substr(
               std::string_view{"--benchmark-profile="}.size());
         else if(svArg.starts_with("--benchmark-trials=")) {
            std::string const strValue {svArg.substr(
               std::string_view{"--benchmark-trials="}.size())};
            std::size_t uParsed {};
            unsigned long const uValue=std::stoul(strValue,&uParsed);
            if(uParsed!=strValue.size()||uValue<1||uValue>10)
               throw std::invalid_argument {"Benchmark trials must be 1..10"};
            uSuiteTrials=static_cast<unsigned>(uValue);
         }
         else if(svArg.starts_with("--mesa-backend="))
            theDriver=tensor_nebula::ParseMesaBackend(
               svArg.substr(std::string_view{"--mesa-backend="}.size()));
         else if(svArg.starts_with("--mesa-adapter="))
            theAdapter=tensor_nebula::ParseMesaAdapter(
               svArg.substr(std::string_view{"--mesa-adapter="}.size()));
         else throw std::invalid_argument {"Unsupported DirectX Prism argument"};
      }
#if defined(ADECC_PRISM_CLI)
      if(bBenchmarkSuite) {
         if(bIsolatedChild||bBenchmark||bVerifyGL||bProbeGpu||
            bProbeVulkan||bProbeNativeWgl||bProbeVulkanDevice||
            bProbeZinkCapabilities)
            throw std::invalid_argument {"Benchmark suite cannot combine GPU test flags"};
         return adecc::graphics::RunPrismBenchmarkSuite(uSuiteTrials,
            svBenchmarkProfile,svBenchmarkCases);
      }
      // The supervisor never creates a Vulkan or OpenGL context.
      if(!bIsolatedChild && (bVerifyGL||bBenchmark||bProbeGpu||bProbeVulkan||
         bProbeNativeWgl||bProbeVulkanDevice||bProbeZinkCapabilities))
         return SuperviseGpuTest(bBenchmark,bProbeVulkan);
#else
      if(bBenchmarkSuite)
         throw std::invalid_argument {"Benchmark suite requires directx-prism-cli.exe"};
#endif
      // Restrict only this supervised process to the selected Windows ICD.
      // VK_LOADER_DRIVERS_SELECT operates on real Windows ICD manifest names;
      // D3D12's DXGI selection is intentionally not reused for Vulkan.
      // Validate the effective ICD before entering Mesa wglMakeCurrent.
      if(!svZinkIcd.empty()) {
         if(theDriver!=MesaDriver::zink)
            throw std::invalid_argument {
               "--zink-icd requires --mesa-backend=zink"};
         if(!bProbeNativeWgl && !bProbeGpu && !bVerifyGL && !bBenchmark)
            throw std::invalid_argument {
               "--zink-icd is only supported for Zink graphics tests"};
#if !defined(ADECC_PRISM_CLI)
         throw std::invalid_argument {
            "--zink-icd is supported only by directx-prism-cli.exe"};
#endif
         std::uint32_t uExpectedVendor {};
         wchar_t const* wszDriverManifest {};
         if(svZinkIcd=="intel") {
            uExpectedVendor=0x8086U;
            wszDriverManifest=L"igvk64.json";
         }
         else if(svZinkIcd=="nvidia") {
            uExpectedVendor=0x10DEU;
            wszDriverManifest=L"nv-vk64.json";
         }
         else
            throw std::invalid_argument {
               "--zink-icd must be intel or nvidia"};
         RecordDiagnostic(std::format(
            "SHOWCASE|ZINK_ICD|SELECT|vendor={} manifest={}",
            svZinkIcd,svZinkIcd=="intel"?"igvk64.json":"nv-vk64.json"));
         if(!SetEnvironmentVariableW(L"VK_LOADER_DRIVERS_SELECT",
            wszDriverManifest)) {
            throw std::runtime_error {std::format(
               "Unable to select Vulkan driver manifest (Win32 error {})",
               GetLastError())};
         }
         std::vector<adecc::graphics::VulkanDeviceEvidence> const vecDevices=
            adecc::graphics::EnumerateManagedVulkanDevices();
         for(adecc::graphics::VulkanDeviceEvidence const& theDevice:vecDevices)
            RecordDiagnostic(std::format(
               "SHOWCASE|ZINK_ICD|PHYSICAL_DEVICE|name={} vendor=0x{:04X} "
               "device=0x{:04X} hardware={}",
               theDevice.strName,theDevice.uVendorId,theDevice.uDeviceId,
               theDevice.IsHardware()?"true":"false"));
         bool const bValid=!vecDevices.empty() &&
            std::ranges::all_of(vecDevices,
               [uExpectedVendor](
                  adecc::graphics::VulkanDeviceEvidence const& theDevice) {
                  return theDevice.uVendorId==uExpectedVendor &&
                     theDevice.IsHardware();
               });
         RecordDiagnostic(std::format(
            "SHOWCASE|ZINK_ICD|VERIFY|{}|vendor=0x{:04X} devices={}",
            bValid?"PASS":"FAIL",uExpectedVendor,vecDevices.size()));
         if(!bValid)
            throw std::runtime_error {
               "Vulkan ICD selection did not isolate requested physical GPU"};
      }
      if(bVerify) {
         bool const bPassed=VerifyMath();
         RecordDiagnostic(std::format("SHOWCASE|EXIT|{}",bPassed?0:1));
         return bPassed?0:1;
      }
      if(bProbeVulkan) {
         std::vector<adecc::graphics::VulkanDeviceEvidence> const vecDevices=
            adecc::graphics::EnumerateManagedVulkanDevices();
         adecc::graphics::ReportVulkanDevices(vecDevices);
         for(adecc::graphics::VulkanDeviceEvidence const& theDevice:vecDevices)
            RecordDiagnostic(std::format(
               "SHOWCASE|VULKAN|DEVICE|name={} vendor=0x{:04X} device=0x{:04X} "
               "type={} api={}.{}.{} hardware={}",
               theDevice.strName,theDevice.uVendorId,theDevice.uDeviceId,
               static_cast<int>(theDevice.theType),
               VK_API_VERSION_MAJOR(theDevice.uApiVersion),
               VK_API_VERSION_MINOR(theDevice.uApiVersion),
               VK_API_VERSION_PATCH(theDevice.uApiVersion),
               theDevice.IsHardware()?"true":"false"));
         bool const bHasHardware=std::ranges::any_of(vecDevices,
            [](adecc::graphics::VulkanDeviceEvidence const& theDevice) {
               return theDevice.IsHardware();
            });
         std::println("SHOWCASE|RESULT|{}|Vulkan ICD physical GPU inventory",
            bHasHardware?"PASS":"FAIL");
         RecordDiagnostic(std::format(
            "SHOWCASE|VULKAN|INVENTORY|{}|devices={}",
            bHasHardware?"PASS":"FAIL",vecDevices.size()));
         RecordDiagnostic(std::format("SHOWCASE|EXIT|{}",bHasHardware?0:1));
         return bHasHardware?0:1;
      }
      if(bProbeZinkCapabilities) {
         RecordDiagnostic(std::format(
            "SHOWCASE|DISPATCH|zink-capabilities|vendor={}",
            svZinkCapabilityVendor));
         bool const bCompleted=adecc::graphics::ProbeManagedZinkCapabilities(
            svZinkCapabilityVendor,&RecordDiagnostic);
         RecordDiagnostic(std::format(
            "SHOWCASE|EXIT|{}",bCompleted?0:1));
         return bCompleted?0:1;
      }
      if(bProbeVulkanDevice) {
         RecordDiagnostic(std::format(
            "SHOWCASE|DISPATCH|vulkan-logical-device|vendor={}",svVulkanVendor));
         bool const bPassed=adecc::graphics::ProbeManagedVulkanLogicalDevice(
            svVulkanVendor,&RecordDiagnostic);
         RecordDiagnostic(std::format("SHOWCASE|RESULT|{}|Vulkan logical device {}",
            bPassed?"PASS":"FAIL",svVulkanVendor));
         RecordDiagnostic(std::format("SHOWCASE|EXIT|{}",bPassed?0:1));
         return bPassed?0:1;
      }
      if(bProbeNativeWgl) {
         RecordDiagnostic("SHOWCASE|DISPATCH|native-wgl-probe|begin");
         tensor_nebula::SelectMesaBackend(theDriver,theAdapter);
         RecordDiagnostic("SHOWCASE|DISPATCH|native-wgl-probe|mesa-selected");
         bool const bPassed=adecc::graphics::ProbeNativeMesaWgl(&RecordDiagnostic);
         RecordDiagnostic(std::format("SHOWCASE|RESULT|{}|Native Mesa WGL probe",
            bPassed?"PASS":"FAIL"));
         RecordDiagnostic(std::format("SHOWCASE|EXIT|{}",bPassed?0:1));
         return bPassed?0:1;
      }
      RecordDiagnostic(std::format(
         "SHOWCASE|DISPATCH|{}|driver={} adapter={}",
         bProbeGpu?"gpu-probe":bBenchmark?"gpu-benchmark":
         bVerifyGL?"gl-verification":"interactive",
         tensor_nebula::arrMesaDrivers.at(static_cast<std::size_t>(theDriver)),
         tensor_nebula::arrAdapters.at(static_cast<std::size_t>(theAdapter))));
#if defined(ADECC_PRISM_CLI)
      if(bBenchmark) {
         bool const bPassed=adecc::graphics::RunPrismGoogleBenchmark(
            theDriver,theAdapter,svPrismShader,ADECC_MESA_OPENGL_DLL,
            &RecordDiagnostic,svBenchmarkProfile);
         RecordDiagnostic(std::format("SHOWCASE|EXIT|{}",bPassed?0:1));
         return bPassed?0:1;
      }
#endif
      bool const bPassed=bProbeGpu?
         ProbeGpu(theDriver,theAdapter):
         Run(theDriver,theAdapter,bVerifyGL,bBenchmark);
      RecordDiagnostic(std::format("SHOWCASE|EXIT|{}",bPassed?0:1));
      return bPassed?0:1;
   }
   catch(std::exception const& aError) {
      RecordDiagnostic(std::format("SHOWCASE|ERROR|{}",aError.what()));
      std::println(stderr,"SHOWCASE|ERROR|{}",aError.what());
      return 2;
   }
}
