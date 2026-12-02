// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "../common/GraphicsDllImports.h"
#include "../common/OpenGLShowcase.h"
#include "../common/ManagedMesaControls.h"
#include "GeometryLab.h"
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <exception>
#include <future>
#include <memory>
#include <numbers>
#include <print>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace cathedral;
using tensor_nebula::MesaDriver;
using tensor_nebula::PreferredAdapter;
using Clock=std::chrono::steady_clock;

struct Snapshot {
   Scene aScene;
   double flMilliseconds{};
   };

Snapshot Compute(int iMode,int iCount,int iPattern,double flPhase,std::string strPath) {
   auto const aStart=Clock::now();
   Scene aScene=iMode<2?MakePlanar(MakeSites(iCount,iPattern,flPhase)):
      iMode==2?MakeSpatial(iCount,flPhase):LoadModel(strPath);
   return {std::move(aScene),std::chrono::duration<double,std::milli>(Clock::now()-aStart).count()};
   }

TEST_CASE("Delaunay topology and Voronoi dual") {
   std::vector<Point2> const vecSites{{0,0},{1,0},{1,1},{0,1},{.45,.55}};
   Scene const aScene=MakePlanar(vecSites);
   CHECK(aScene.uVertices==5);
   CHECK(aScene.uEdges==8);
   CHECK(aScene.uFaces==4);
   CHECK(aScene.flArea==doctest::Approx(1.0));
   CHECK_FALSE(aScene.vecDual.empty());
   CHECK(CGAL::squared_distance(Point2(0,0),Point2(3,4))==doctest::Approx(25.0));
   }

TEST_CASE("Spatial convex hull topology and measure") {
   Scene const aScene=MakeSpatial(256,.25);
   CHECK(aScene.boClosed);
   CHECK(aScene.uVertices+ aScene.uFaces==aScene.uEdges+2);
   CHECK(aScene.flArea>0);
   CHECK(aScene.flVolume>0);
   }

TEST_CASE("Assimp tetrahedron and architectural model") {
   constexpr std::string_view svObj{
      "v 0 1 0\nv -1 -1 1\nv 1 -1 1\nv 0 -1 -1\n"
      "f 1 2 3\nf 1 3 4\nf 1 4 2\nf 2 4 3\n"};
   Assimp::Importer aImporter;
   auto const* pScene=aImporter.ReadFileFromMemory(svObj.data(),svObj.size(),
      aiProcess_Triangulate|aiProcess_JoinIdenticalVertices,"obj");
   REQUIRE(pScene!=nullptr);
   Scene const aTetra=ImportScene(*pScene);
   CHECK(aTetra.vecFaces.size()==4);
   CHECK(aTetra.uFaces==4);
   CHECK(aTetra.boClosed);
   CHECK(aTetra.flVolume>0);
   Scene const aCathedral=LoadModel({});
   CHECK(aCathedral.vecFaces.size()==2112);
   CHECK(aCathedral.uFaces==2112);
   }

bool Verify() {
   doctest::Context aContext;
   aContext.setOption("no-colors",true);
   bool const boPass=aContext.run()==0;
   std::println("SHOWCASE|CHECK|cgal-assimp-doctest|{}",boPass?"PASS":"FAIL");
   std::println("SHOWCASE|RESULT|{}|Geometry Cathedral",boPass?"PASS":"FAIL");
   return boPass;
   }

struct Camera {
   float flYaw=.35F,flPitch=.45F,flZoom=1.F,flPanX{},flPanY{};
   };

struct Projected {
   ImVec2 aPos;
   double flDepth;
   };

void DrawStage(Scene const& aScene,int iMode,Camera const& aCamera,
   bool boFaces,bool boEdges,bool boPoints,float flGlow) {
   ImVec2 const aOrigin=ImGui::GetCursorScreenPos();
   ImVec2 const aSize=ImGui::GetContentRegionAvail();
   if(aSize.x<10||aSize.y<10)return;
   ImGui::InvisibleButton("geometry-stage",aSize,
      ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
   ImDrawList* pDraw=ImGui::GetWindowDrawList();
   ImVec2 const aEnd{aOrigin.x+aSize.x,aOrigin.y+aSize.y};
   pDraw->PushClipRect(aOrigin,aEnd,true);
   pDraw->AddRectFilledMultiColor(aOrigin,aEnd,IM_COL32(6,12,30,255),
      IM_COL32(15,9,38,255),IM_COL32(5,25,40,255),IM_COL32(7,12,27,255));
   for(int i=1;i<12;++i) {
      float const flX=aOrigin.x+aSize.x*i/12;
      float const flY=aOrigin.y+aSize.y*i/12;
      pDraw->AddLine({flX,aOrigin.y},{flX,aEnd.y},IM_COL32(56,100,150,30));
      pDraw->AddLine({aOrigin.x,flY},{aEnd.x,flY},IM_COL32(56,100,150,30));
      }
   bool const boSpatial=iMode>=2;
   Vec3 aCenter{};
   double flRadius=3.0;
   if(boSpatial&&!aScene.vecPoints.empty()) {
      Vec3 aMin=aScene.vecPoints.front(),aMax=aMin;
      for(auto const& aP:aScene.vecPoints) {
         aMin.x=std::min(aMin.x,aP.x);aMin.y=std::min(aMin.y,aP.y);aMin.z=std::min(aMin.z,aP.z);
         aMax.x=std::max(aMax.x,aP.x);aMax.y=std::max(aMax.y,aP.y);aMax.z=std::max(aMax.z,aP.z);
         }
      aCenter={(aMin.x+aMax.x)*.5,(aMin.y+aMax.y)*.5,(aMin.z+aMax.z)*.5};
      flRadius=std::max({aMax.x-aMin.x,aMax.y-aMin.y,aMax.z-aMin.z,.001})*.65;
      }
   double const flCy=std::cos(aCamera.flYaw),flSy=std::sin(aCamera.flYaw);
   double const flCp=std::cos(aCamera.flPitch),flSp=std::sin(aCamera.flPitch);
   float const flScale=std::min(aSize.x,aSize.y)*.43F*aCamera.flZoom;
   auto const Project=[&](Vec3 const& aP) -> Projected {
      double const x=(aP.x-aCenter.x)/flRadius,y=(aP.y-aCenter.y)/flRadius,z=(aP.z-aCenter.z)/flRadius;
      double const x1=boSpatial?flCy*x+flSy*z:flCy*x-flSy*y;
      double const z1=boSpatial?-flSy*x+flCy*z:0;
      double const y1=boSpatial?flCp*y-flSp*z1:flSy*x+flCy*y;
      double const z2=boSpatial?flSp*y+flCp*z1:0;
      double const flPerspective=boSpatial?3.5/std::max(1.0,3.5-z2):1;
      return {{aOrigin.x+aSize.x*.5F+aCamera.flPanX+float(x1*flPerspective)*flScale,
         aOrigin.y+aSize.y*.5F+aCamera.flPanY-float(y1*flPerspective)*flScale},z2};
      };
   struct Face { std::array<Projected,3> arrP;double flDepth; };
   if(boFaces) {
      std::vector<Face> vecProjected(aScene.vecFaces.size());
      oneapi::tbb::parallel_for(std::size_t{0},vecProjected.size(),[&](std::size_t u) {
         auto const& aF=aScene.vecFaces[u];
         auto& aOut=vecProjected[u];
         for(int i=0;i<3;++i)aOut.arrP[i]=Project(aF[i]);
         aOut.flDepth=(aOut.arrP[0].flDepth+aOut.arrP[1].flDepth+aOut.arrP[2].flDepth)/3;
         });
      if(boSpatial)std::sort(vecProjected.begin(),vecProjected.end(),
         [](Face const& a,Face const& b){return a.flDepth<b.flDepth;});
      for(std::size_t u=0;u<vecProjected.size();++u) {
         auto const& aF=vecProjected[u];
         float const flHue=boSpatial?float(.56+.20*std::clamp(aF.flDepth,-1.0,1.0)):
            float(std::fmod(u*.61803398875,1.0));
         ImU32 const uColor=ImGui::ColorConvertFloat4ToU32(
            ImColor::HSV(flHue,.70F,boSpatial?.85F:.62F,boSpatial?.62F:.30F).Value);
         pDraw->AddTriangleFilled(aF.arrP[0].aPos,aF.arrP[1].aPos,aF.arrP[2].aPos,uColor);
         }
      }
   if(boEdges)for(auto const& aEdge:aScene.vecEdges) {
      auto const a=Project(aEdge[0]).aPos,b=Project(aEdge[1]).aPos;
      if(iMode!=1)pDraw->AddLine(a,b,IM_COL32(72,196,250,boSpatial?95:125),1.0F);
      }
   if(!boSpatial && (iMode==1||boEdges))for(auto const& aEdge:aScene.vecDual) {
      auto const a=Project(aEdge[0]).aPos,b=Project(aEdge[1]).aPos;
      pDraw->AddLine(a,b,IM_COL32(255,172,54,30),flGlow*3);
      pDraw->AddLine(a,b,IM_COL32(255,211,113,220),1.7F);
      }
   if(boPoints)for(auto const& aP:aScene.vecPoints) {
      ImVec2 const a=Project(aP).aPos;
      pDraw->AddCircleFilled(a,flGlow*2.6F,IM_COL32(55,218,255,32),8);
      pDraw->AddCircleFilled(a,1.8F,IM_COL32(170,245,255,230),8);
      }
   pDraw->AddText({aOrigin.x+20,aOrigin.y+18},IM_COL32(132,221,255,255),
      aScene.strName.c_str());
   pDraw->AddRect(aOrigin,aEnd,IM_COL32(66,137,198,150),5.F);
   pDraw->PopClipRect();
   }

void Interactive(MesaDriver eDriver,PreferredAdapter eAdapter) {
   OpenGLShowcase aApp{"BuildEngine | GEOMETRY CATHEDRAL",ADECC_MESA_OPENGL_DLL,1600,950};
   adecc::graphics::MesaBackendControls aBackend(eDriver,eAdapter);
   adecc::graphics::GpuPassTimer aTimer;
   std::string const strRenderer=tensor_nebula::ActualOpenGLRenderer();
   std::future<Snapshot> aFuture;
   std::unique_ptr<Snapshot> pSnapshot;
   int iMode=0,iCount=512,iPattern=0,iDisplayedMode=0,iQueuedMode=0;
   float flPhase=.25F,flGlow=2.F;
   bool boFaces=true,boEdges=true,boPoints=true,boRotate=true,boDirty=true,boContinue=true;
   Camera aCamera;
   std::array<char,1024> arrPath{};
   std::string strError;
   auto aLastCaption=Clock::now();
   while(aApp.Running() && boContinue) {
      if(aFuture.valid() && aFuture.wait_for(std::chrono::milliseconds{0})==std::future_status::ready) {
         try {
            auto aResult=aFuture.get();
            pSnapshot=std::make_unique<Snapshot>(std::move(aResult));
            iDisplayedMode=iQueuedMode;
            strError.clear();
            }
         catch(std::exception const& aError) {strError=aError.what();}
         }
      if(boDirty && !aFuture.valid()) {
         boDirty=false;iQueuedMode=iMode;
         aFuture=std::async(std::launch::async,Compute,iMode,iCount,iPattern,double(flPhase),
            std::string(arrPath.data()));
         }
      aApp.BeginFrame();
      ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
      ImGui::Begin("GEOMETRY CATHEDRAL",nullptr,ImGuiWindowFlags_NoDecoration|
         ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize);
      OpenGLShowcase::Header("GEOMETRY CATHEDRAL / COMPUTATIONAL SPACE",
         "CGAL exact predicates | Delaunay / Voronoi duality | convex polyhedra | Assimp scene import");
      float const flSidebar=std::clamp(ImGui::GetContentRegionAvail().x*.24F,270.F,380.F);
      ImGui::BeginChild("Control chamber",{flSidebar,0},ImGuiChildFlags_Borders);
      if(ImGui::Combo("Experiment",&iMode,"Delaunay lattice\0Voronoi cathedral\0Crystal hull / 3D\0Assimp model explorer\0"))
         boDirty=true;
      if(iMode<3) {
         if(ImGui::SliderInt("Sites",&iCount,64,2048))boDirty=true;
         if(iMode<2 && ImGui::Combo("Distribution",&iPattern,"Phyllotaxis\0Spiral arms\0Warped lattice\0"))boDirty=true;
         if(ImGui::SliderFloat("Deformation",&flPhase,0.F,6.28F))boDirty=true;
         }
      else {
         ImGui::InputText("Model path",arrPath.data(),arrPath.size());
         if(ImGui::Button("Import model"))boDirty=true;
         if(ImGui::Button("Architectural default")) {arrPath.fill(0);boDirty=true;}
         }
      ImGui::Checkbox("Shaded faces",&boFaces);
      ImGui::Checkbox("Edges / dual",&boEdges);
      ImGui::Checkbox("Sites / vertices",&boPoints);
      ImGui::Checkbox("Auto orbit",&boRotate);
      ImGui::SliderFloat("Glow",&flGlow,1.F,3.F);
      ImGui::SliderFloat("Zoom",&aCamera.flZoom,.25F,3.F);
      if(ImGui::Button("Reset camera"))aCamera=Camera{};
      ImGui::TextWrapped("Drag left: orbit. Drag right: pan. Wheel: zoom.");
      ImGui::SeparatorText("MATHEMATICAL EVIDENCE");
      if(aFuture.valid())ImGui::TextDisabled("Computing new snapshot...");
      if(!strError.empty())ImGui::TextWrapped("Error: %s",strError.c_str());
      if(pSnapshot) {
         auto const& a=pSnapshot->aScene;
         ImGui::Text("Vertices / sites: %zu",a.uVertices);
         ImGui::Text("Edges: %zu",a.uEdges);
         ImGui::Text("Faces: %zu",a.uFaces);
         ImGui::Text("Area: %.6f",a.flArea);
         if(iDisplayedMode>=2) {
            ImGui::Text("Closed mesh: %s",a.boClosed?"yes":"no");
            if(a.boClosed)ImGui::Text("Volume: %.6f",a.flVolume);
            ImGui::Text("Euler V-E+F: %lld",static_cast<long long>(a.uVertices)-
               static_cast<long long>(a.uEdges)+static_cast<long long>(a.uFaces));
            }
         else ImGui::Text("Clipped dual edges: %zu",a.vecDual.size());
         ImGui::Text("Geometry build: %.3f ms",pSnapshot->flMilliseconds);
         }
      ImGui::Text("GPU draw avg: %.3f ms",aTimer.AverageMilliseconds());
      if(aBackend.Draw(strRenderer))boContinue=false;
      ImGui::EndChild();
      ImGui::SameLine();
      ImGui::BeginChild("Geometry stage",{0,0});
      if(boRotate)aCamera.flYaw+=ImGui::GetIO().DeltaTime*.22F;
      if(pSnapshot) {
         DrawStage(pSnapshot->aScene,iDisplayedMode,aCamera,boFaces,boEdges,boPoints,flGlow);
         if(ImGui::IsItemHovered()) {
            auto const& aIO=ImGui::GetIO();
            aCamera.flZoom=std::clamp(aCamera.flZoom+aIO.MouseWheel*.12F,.25F,3.F);
            if(ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
               aCamera.flYaw+=aIO.MouseDelta.x*.008F;
               aCamera.flPitch=std::clamp(aCamera.flPitch+aIO.MouseDelta.y*.008F,-1.5F,1.5F);
               }
            if(ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
               aCamera.flPanX+=aIO.MouseDelta.x;aCamera.flPanY+=aIO.MouseDelta.y;
               }
            }
         }
      else ImGui::TextUnformatted("Building geometry...");
      ImGui::EndChild();ImGui::End();
      (void)aTimer.Begin();
      aApp.EndFrame();
      aTimer.End();
      if(Clock::now()-aLastCaption>std::chrono::milliseconds{500}) {
         adecc::graphics::UpdateGpuCaption(aApp.Window(),"Geometry Cathedral",eDriver,aTimer);
         aLastCaption=Clock::now();
         }
      }
   }
}

int main(int iArgc,char const* const* pszArgv) {
   try {
      MesaDriver eDriver=MesaDriver::d3d12;
      PreferredAdapter eAdapter=PreferredAdapter::automatic;
      for(int i=1;i<iArgc;++i) {
         std::string_view const svArg=pszArgv[i];
         if(svArg=="--verify")return Verify()?0:1;
         if(svArg.starts_with("--mesa-backend="))
            eDriver=tensor_nebula::ParseMesaBackend(svArg.substr(15));
         else if(svArg.starts_with("--mesa-adapter="))
            eAdapter=tensor_nebula::ParseMesaAdapter(svArg.substr(15));
         }
      tensor_nebula::SelectMesaBackend(eDriver,eAdapter);
      Interactive(eDriver,eAdapter);
      return 0;
      }
   catch(std::exception const& aError) {
      std::println(stderr,"SHOWCASE|ERROR|{}",aError.what());
      return 2;
      }
   }
