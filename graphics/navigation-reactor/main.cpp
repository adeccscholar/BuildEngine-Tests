#include "../common/GraphicsDllImports.h"
#include "../common/OpenGLShowcase.h"
#include "../common/ManagedMesaControls.h"

#include <Recast.h>
#include <oneapi/tbb/task_arena.h>
#include <oneapi/tbb/task_group.h>
#include "NavigationPath.h"
#include "TerrainView.h"
#include "TerrainGL.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <cstdint>
#include <utility>
#include <numbers>
#include <print>
#include <stdexcept>
#include <string_view>
#include <string>
#include <chrono>
#include <thread>
#include <atomic>
#include <format>
#include <vector>

namespace {
constexpr int iColumns = 81;
constexpr int iRows = 51;
constexpr float flCellSize = 0.2F;

struct RecastField {
   struct FieldDeleter {
      void operator()(rcHeightfield* const pField) const noexcept {
         if(pField != nullptr) rcFreeHeightField(pField);
      }
   };
   std::unique_ptr<rcHeightfield, FieldDeleter> pHeightfield;
   std::vector<unsigned char> vecArea;
   std::vector<float> vecVertices;
   std::vector<int> vecTriangles;
   int iWalkableTriangles {};
   int iTotalTriangles {};
   int iCells {};
   NavigationRoute theRoute;
};

/**
\brief Builds and rasterizes a real Recast terrain heightfield.
\details A deterministic triangular landscape is passed through the upstream
         rcMarkWalkableTriangles and rcRasterizeTriangles algorithms.
\param flSlope Maximum walkable slope in degrees.
\param flRuggedness Vertical relief multiplier.
\returns Owned rasterized heightfield and count of walkable surface triangles.
\throw std::runtime_error If heightfield allocation or rasterization fails.
*/
RecastField BuildField(float const flSlope, float const flRuggedness) {
   RecastField theField;
   std::vector<float> vecVertices;
   std::vector<int> vecTriangles;
   vecVertices.reserve(static_cast<std::size_t>(iColumns * iRows * 3));
   vecTriangles.reserve(static_cast<std::size_t>((iColumns - 1) * (iRows - 1) * 6));
   for(int iZ = 0; iZ < iRows; ++iZ) {
      for(int iX = 0; iX < iColumns; ++iX) {
         float const flX = static_cast<float>(iX) * flCellSize;
         float const flZ = static_cast<float>(iZ) * flCellSize;
         float const flR = std::hypot(flX - 8.0F, flZ - 5.0F);
         float const flY = flRuggedness * (
            1.7F * std::sin(flR * 1.35F) * std::exp(-flR * .17F) +
            .38F * std::cos(flX * 2.2F) * std::sin(flZ * 1.9F));
         vecVertices.push_back(flX);
         vecVertices.push_back(flY);
         vecVertices.push_back(flZ);
      }
   }
   for(int iZ = 0; iZ + 1 < iRows; ++iZ) {
      for(int iX = 0; iX + 1 < iColumns; ++iX) {
         int const iA = iZ * iColumns + iX;
         int const iB = iA + 1;
         int const iC = iA + iColumns;
         int const iD = iC + 1;
         vecTriangles.insert(vecTriangles.end(), {iA, iC, iB, iB, iC, iD});
      }
   }
   theField.iTotalTriangles = static_cast<int>(vecTriangles.size() / 3);
   theField.vecArea.resize(static_cast<std::size_t>(theField.iTotalTriangles), RC_NULL_AREA);
   rcContext theContext { false };
   rcMarkWalkableTriangles(&theContext, flSlope, vecVertices.data(),
                           static_cast<int>(vecVertices.size() / 3),
                           vecTriangles.data(), theField.iTotalTriangles,
                           theField.vecArea.data());
   theField.iWalkableTriangles = static_cast<int>(std::count(
      theField.vecArea.begin(), theField.vecArea.end(), static_cast<unsigned char>(RC_WALKABLE_AREA)));

   float arrBoundsMin[3] {};
   float arrBoundsMax[3] {};
   rcCalcBounds(vecVertices.data(), static_cast<int>(vecVertices.size() / 3), arrBoundsMin, arrBoundsMax);
   arrBoundsMin[1] -= 2.0F;
   arrBoundsMax[1] += 2.0F;
   int iWidth {}, iHeight {};
   rcCalcGridSize(arrBoundsMin, arrBoundsMax, flCellSize, &iWidth, &iHeight);
   theField.pHeightfield.reset(rcAllocHeightfield());
   if(!theField.pHeightfield ||
      !rcCreateHeightfield(&theContext, *theField.pHeightfield, iWidth, iHeight,
                           arrBoundsMin, arrBoundsMax, flCellSize, .12F) ||
      !rcRasterizeTriangles(&theContext, vecVertices.data(),
                            static_cast<int>(vecVertices.size() / 3),
                            vecTriangles.data(), theField.vecArea.data(),
                            theField.iTotalTriangles, *theField.pHeightfield))
      throw std::runtime_error { "Recast native terrain rasterization failed" };
   theField.iCells = rcGetHeightFieldSpanCount(&theContext, *theField.pHeightfield);
   theField.vecVertices = std::move(vecVertices);
   theField.vecTriangles = std::move(vecTriangles);
   return theField;
}

/**
\brief Runs Recast heightfield and Detour corridor construction through oneTBB.
\details Repeated UI edits replace pending requests; the native GL renderer
   receives only complete immutable results on the SDL event thread.
*/
class AsyncNavigationBuild final {
   struct Request {
      float flSlope {};
      float flRelief {};
      bool bObstacle {};
      std::uint64_t uRevision {};
   };
public:
   struct Result {
      std::shared_ptr<RecastField const> pField;
      std::uint64_t uRevision {};
      bool bObstacle {};
      std::string strError;
   };
private:
   std::mutex theMutex;
   std::optional<Request> optPending;
   std::optional<Result> optCompleted;
   oneapi::tbb::task_group theTasks;
   oneapi::tbb::task_arena theArena {
      std::max(1,std::min(4,oneapi::tbb::this_task_arena::max_concurrency()-2))
   };
   std::uint64_t uNextRevision {};
   bool bScheduled {};
   bool bStopping {};

   void Run() noexcept {
      for(;;) {
         Request theRequest;
         {
            std::scoped_lock theLock {theMutex};
            if(bStopping || !optPending) {
               bScheduled=false;
               return;
            }
            theRequest=*optPending;
            optPending.reset();
         }
         Result theResult;
         theResult.uRevision=theRequest.uRevision;
         theResult.bObstacle=theRequest.bObstacle;
         try {
            RecastField theField=BuildField(theRequest.flSlope,theRequest.flRelief);
            theField.theRoute=BuildNavigationRoute(
               theField.vecVertices,theField.vecTriangles,
               theRequest.flSlope,theRequest.flRelief,theRequest.bObstacle);
            theResult.pField=std::make_shared<RecastField const>(
               std::move(theField));
         }
         catch(std::exception const& aError) {
            theResult.strError=aError.what();
         }
         catch(...) {
            theResult.strError="Unknown Recast/Detour worker failure";
         }
         {
            std::scoped_lock theLock {theMutex};
            if(!bStopping)
               optCompleted=std::move(theResult);
         }
      }
   }

public:
   /** \brief Creates an idle native navigation worker. */
   AsyncNavigationBuild()=default;
   AsyncNavigationBuild(AsyncNavigationBuild const&)=delete;
   AsyncNavigationBuild& operator=(AsyncNavigationBuild const&)=delete;

   /** \brief Joins work and destroys native navigation results. */
   ~AsyncNavigationBuild() {
      {
         std::scoped_lock theLock {theMutex};
         bStopping=true;
         optPending.reset();
      }
      try { theTasks.wait(); }
      catch(...) {}
   }

   /**
   \brief Enqueues only the newest pending navigation settings.
   \param flSlope Walkable slope in degrees.
   \param flRelief Terrain relief factor.
   \param bObstacle Whether the center obstacle is present.
   \returns A strictly increasing settings revision.
   \throw std::exception If oneTBB cannot accept a task.
   */
   [[nodiscard]] std::uint64_t RequestBuild(float const flSlope,
      float const flRelief,bool const bObstacle) {
      bool bStart=false;
      std::uint64_t uRevision {};
      {
         std::scoped_lock theLock {theMutex};
         uRevision=++uNextRevision;
         optPending=Request {flSlope,flRelief,bObstacle,uRevision};
         if(!bScheduled) {
            bScheduled=true;
            bStart=true;
         }
      }
      if(bStart) {
         try {
            theArena.execute([this] {
               theTasks.run([this] { Run(); });
            });
         }
         catch(...) {
            std::scoped_lock theLock {theMutex};
            bScheduled=false;
            throw;
         }
      }
      return uRevision;
   }

   /** \brief Returns the newest completed Recast/Detour result without waiting. */
   [[nodiscard]] std::optional<Result> TakeCompleted() {
      std::scoped_lock theLock {theMutex};
      std::optional<Result> optResult=std::move(optCompleted);
      optCompleted.reset();
      return optResult;
   }
};

/**
\brief Renders native Recast terrain in a separate Softpipe SDL/WGL context.
\details Two worker-owned TerrainGL framebuffers are alternated so ImGui
   never samples a texture that is currently being rewritten. The worker
   consumes immutable Recast/Detour snapshots and camera settings, and
   publishes only GL-completed textures to the main window.
\note This interactive-only software path does not modify --verify-gl
   or D3D12/Zink rendering and is subject to native WGL acceptance.
*/
class SoftpipeNavigationRenderer final {
   SDL_Window* pWindow {};
   SDL_GLContext pWorkerContext {};
   std::array<std::unique_ptr<TerrainGL>,2> arrRenderer {};
   std::array<std::uint64_t,2> arrRevision {};
   oneapi::tbb::task_group theTasks;
   std::atomic<bool> bBusy {false};
   std::atomic<int> iReady {-1};
   std::atomic<GLuint> uReadyTexture {};
   std::atomic<double> flReadyMilliseconds {};
   int iDisplayed {-1};
   GLuint uDisplayedTexture {};
   adecc::graphics::GpuRollingAverage theAverage;
   std::string strFailure;

public:
   /**
   \brief Creates a shared GL context while the SDL presentation context is active.
   \param pApplicationWindow The living SDL/OpenGL window.
   \throw std::runtime_error When WGL cannot establish context sharing.
   */
   explicit SoftpipeNavigationRenderer(SDL_Window* const pApplicationWindow):
      pWindow(pApplicationWindow) {
      SDL_GLContext const pUiContext=SDL_GL_GetCurrentContext();
      if(!pUiContext || !pWindow)
         throw std::runtime_error {"Navigation Softpipe UI context missing"};
      if(SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT,1)!=0)
         throw std::runtime_error {
            std::format("Navigation Softpipe sharing: {}",SDL_GetError())};
      pWorkerContext=SDL_GL_CreateContext(pWindow);
      (void)SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT,0);
      std::string const strCreationError=SDL_GetError();
      if(SDL_GL_MakeCurrent(pWindow,pUiContext)!=0)
         throw std::runtime_error {
            std::format("Navigation Softpipe context restore: {}",SDL_GetError())};
      if(!pWorkerContext)
         throw std::runtime_error {
            std::format("Navigation Softpipe context creation: {}",strCreationError)};
   }
   SoftpipeNavigationRenderer(SoftpipeNavigationRenderer const&)=delete;
   SoftpipeNavigationRenderer& operator=(SoftpipeNavigationRenderer const&)=delete;

   /** \brief Joins all GL work and releases the shared context before SDL destruction. */
   ~SoftpipeNavigationRenderer() noexcept {
      theTasks.wait();
      if(!pWorkerContext)
         return;
      SDL_GLContext const pPrevious=SDL_GL_GetCurrentContext();
      if(SDL_GL_MakeCurrent(pWindow,pWorkerContext)==0) {
         for(std::unique_ptr<TerrainGL>& pRenderer : arrRenderer)
            pRenderer.reset();
         (void)SDL_GL_MakeCurrent(pWindow,pPrevious);
      }
      SDL_GL_DeleteContext(pWorkerContext);
   }

   /**
   \brief Enqueues one complete native terrain draw using the newest snapshot.
   \details The 320x180 maximum preview scales the output workload only.
      Native Recast/Detour geometry and selected overlays remain unchanged.
   \param pField Immutable completed Recast terrain and Detour route.
   \param uRevision Accepted numerical mesh revision.
   \param theCamera User-selected orbit camera.
   \param flPhase Agent animation phase.
   \param bWireframe Render wireframe mode.
   \param bShowNavMesh Render Detour detail triangles.
   \param bShowCorridor Render Detour corridor.
   \param iRequestedWidth Requested scene pixel width.
   \param iRequestedHeight Requested scene pixel height.
   \returns True if a new oneTBB draw was scheduled.
   \throw std::exception If task scheduling fails.
   */
   [[nodiscard]] bool Queue(std::shared_ptr<RecastField const> const& pField,
      std::uint64_t const uRevision,TerrainCamera const& theCamera,
      float const flPhase,bool const bWireframe,bool const bShowNavMesh,
      bool const bShowCorridor,int const iRequestedWidth,
      int const iRequestedHeight) {
      if(!pField || bBusy.load(std::memory_order_acquire) ||
         iReady.load(std::memory_order_acquire)>=0)
         return false;
      double const flScale=std::min({
         1.0,
         320.0/static_cast<double>(std::max(1,iRequestedWidth)),
         180.0/static_cast<double>(std::max(1,iRequestedHeight))
      });
      int const iWidth=std::max(1,static_cast<int>(iRequestedWidth*flScale));
      int const iHeight=std::max(1,static_cast<int>(iRequestedHeight*flScale));
      int const iTarget=iDisplayed==0?1:0;
      bBusy.store(true,std::memory_order_release);
      try {
         theTasks.run([this,pField,uRevision,theCamera,flPhase,bWireframe,
            bShowNavMesh,bShowCorridor,iWidth,iHeight,iTarget] {
            GLuint uQuery {};
            bool bQueryActive=false;
            try {
               if(SDL_GL_MakeCurrent(pWindow,pWorkerContext)!=0)
                  throw std::runtime_error {
                     std::format("Navigation GL worker MakeCurrent: {}",SDL_GetError())};
               if(!arrRenderer[iTarget])
                  arrRenderer[iTarget]=std::make_unique<TerrainGL>();
               if(arrRevision[iTarget]!=uRevision) {
                  arrRenderer[iTarget]->SetTerrain(
                     pField->vecVertices,pField->vecTriangles,pField->vecArea);
                  arrRenderer[iTarget]->SetRoute(pField->theRoute.vecPoints);
                  arrRenderer[iTarget]->SetNavigationMesh(
                     pField->theRoute.vecNavigationTriangles);
                  arrRevision[iTarget]=uRevision;
               }
               glGenQueries(1,&uQuery);
               if(!uQuery)
                  throw std::runtime_error {"Navigation GL timer unavailable"};
               glBeginQuery(GL_TIME_ELAPSED,uQuery);
               bQueryActive=true;
               GLuint const uTexture=arrRenderer[iTarget]->Render(
                  iWidth,iHeight,theCamera,flPhase,bWireframe,
                  bShowNavMesh,bShowCorridor);
               glEndQuery(GL_TIME_ELAPSED);
               bQueryActive=false;
               glFinish();
               GLuint64 uNanoseconds {};
               glGetQueryObjectui64v(uQuery,GL_QUERY_RESULT,&uNanoseconds);
               glDeleteQueries(1,&uQuery);
               uQuery=0;
               GLenum const eError=glGetError();
               if(eError!=GL_NO_ERROR)
                  throw std::runtime_error {
                     std::format("Navigation GL worker error 0x{:04X}",
                        static_cast<unsigned int>(eError))};
               if(SDL_GL_MakeCurrent(pWindow,nullptr)!=0)
                  throw std::runtime_error {
                     std::format("Navigation GL worker detach: {}",SDL_GetError())};
               uReadyTexture.store(uTexture,std::memory_order_relaxed);
               flReadyMilliseconds.store(
                  static_cast<double>(uNanoseconds)/1000000.0,
                  std::memory_order_relaxed);
               iReady.store(iTarget,std::memory_order_release);
            }
            catch(std::exception const& aError) {
               strFailure=aError.what();
               if(bQueryActive)
                  glEndQuery(GL_TIME_ELAPSED);
               if(uQuery)
                  glDeleteQueries(1,&uQuery);
               (void)SDL_GL_MakeCurrent(pWindow,nullptr);
            }
            catch(...) {
               strFailure="Unknown Navigation Softpipe GL worker failure";
               if(bQueryActive)
                  glEndQuery(GL_TIME_ELAPSED);
               if(uQuery)
                  glDeleteQueries(1,&uQuery);
               (void)SDL_GL_MakeCurrent(pWindow,nullptr);
            }
            bBusy.store(false,std::memory_order_release);
         });
      }
      catch(...) {
         bBusy.store(false,std::memory_order_release);
         throw;
      }
      return true;
   }

   /**
   \brief Accepts a completed worker texture without waiting on active work.
   \returns True when a new completed scene is ready.
   \throw std::runtime_error If the GL worker reported an error.
   */
   [[nodiscard]] bool Poll() {
      if(bBusy.load(std::memory_order_acquire))
         return false;
      theTasks.wait();
      if(!strFailure.empty())
         throw std::runtime_error {strFailure};
      int const iNew=iReady.exchange(-1,std::memory_order_acq_rel);
      if(iNew<0)
         return false;
      iDisplayed=iNew;
      uDisplayedTexture=uReadyTexture.load(std::memory_order_relaxed);
      double const flMs=flReadyMilliseconds.load(std::memory_order_relaxed);
      if(std::isfinite(flMs) && flMs>0.0)
         theAverage.Add(flMs);
      return true;
   }

   /** \brief Returns the last completed shared OpenGL color texture. */
   [[nodiscard]] GLuint Texture() const noexcept { return uDisplayedTexture; }

   /** \brief Returns the mean duration of up to 64 completed GL draws. */
   [[nodiscard]] double AverageMilliseconds() const noexcept {
      return theAverage.MeanMilliseconds();
   }
};

void DrawField(RecastField const& theField, ImVec2 const aOrigin, ImVec2 const aSize) {
   ImDrawList* const pDraw = ImGui::GetWindowDrawList();
   pDraw->AddRectFilled(aOrigin, {aOrigin.x + aSize.x, aOrigin.y + aSize.y}, IM_COL32(6, 13, 28, 255), 15.0F);
   pDraw->PushClipRect(aOrigin, {aOrigin.x + aSize.x, aOrigin.y + aSize.y}, true);
   rcHeightfield const& theH = *theField.pHeightfield;
   float const flSize = std::min(aSize.x / static_cast<float>(theH.width),
                                 aSize.y / static_cast<float>(theH.height)) * .9F;
   ImVec2 const aStart {
      aOrigin.x + (aSize.x - flSize * theH.width) * .5F,
      aOrigin.y + (aSize.y - flSize * theH.height) * .5F
   };
   for(int iZ = 0; iZ < theH.height; ++iZ) {
      for(int iX = 0; iX < theH.width; ++iX) {
         rcSpan const* const pSpan = theH.spans[iX + iZ * theH.width];
         if(!pSpan) continue;
         bool bWalkable = false;
         for(rcSpan const* p = pSpan; p != nullptr; p = p->next)
            bWalkable = bWalkable || p->area == RC_WALKABLE_AREA;
         float const flX = aStart.x + iX * flSize;
         float const flY = aStart.y + iZ * flSize;
         pDraw->AddRectFilled({ flX, flY }, { flX + flSize + .3F, flY + flSize + .3F },
            bWalkable ? IM_COL32(28, 213, 191, 230) : IM_COL32(236, 66, 118, 220));
      }
   }
   pDraw->PopClipRect();
}

/**
\brief Draws the Detour-computed path and animated agent on the Recast raster.
\details Projects only the Detour path, without implementing an alternative pathfinder.
\param theField The Recast field and Detour path.
\param aOrigin Viewport position.
\param aSize Viewport size.
\param flPhase Fraction of the route traversed by the agent.
\param bObstacle Whether to display the excluded obstacle region.
\returns Nothing.
\throw Nothing intentionally.
*/
void DrawRoute(RecastField const& theField, ImVec2 const aOrigin, ImVec2 const aSize,
               float const flPhase, bool const bObstacle) {
   rcHeightfield const& theH = *theField.pHeightfield;
   float const flSize = std::min(aSize.x / static_cast<float>(theH.width),
      aSize.y / static_cast<float>(theH.height)) * .9F;
   ImVec2 const aStart {
      aOrigin.x + (aSize.x - flSize * theH.width) * .5F,
      aOrigin.y + (aSize.y - flSize * theH.height) * .5F
   };
   auto const Project = [&](std::array<float, 3> const& arrPoint) -> ImVec2 {
      return {aStart.x + (arrPoint[0] - theH.bmin[0]) / theH.cs * flSize,
              aStart.y + (arrPoint[2] - theH.bmin[2]) / theH.cs * flSize};
   };
   ImDrawList* const pDraw = ImGui::GetWindowDrawList();
   pDraw->PushClipRect(aOrigin, {aOrigin.x + aSize.x, aOrigin.y + aSize.y}, true);
   if(bObstacle) {
      ImVec2 const aCenter = Project({8.0F, 0.0F, 5.0F});
      pDraw->AddCircleFilled(aCenter, 1.8F / theH.cs * flSize, IM_COL32(8, 14, 29, 235));
      pDraw->AddCircle(aCenter, 1.8F / theH.cs * flSize, IM_COL32(255, 91, 131, 255), 0, 3.0F);
   }
   auto const& vecPoints = theField.theRoute.vecPoints;
   if(vecPoints.size() >= 2) {
      float flTotal = 0.0F;
      for(std::size_t u = 1; u < vecPoints.size(); ++u)
         flTotal += std::hypot(vecPoints[u][0] - vecPoints[u - 1][0],
            vecPoints[u][2] - vecPoints[u - 1][2]);
      ImVec2 aAgent = Project(vecPoints.front());
      float flRemaining = flTotal * std::clamp(flPhase, 0.0F, 1.0F);
      for(std::size_t u = 1; u < vecPoints.size(); ++u) {
         ImVec2 const aA = Project(vecPoints[u - 1]);
         ImVec2 const aB = Project(vecPoints[u]);
         pDraw->AddLine(aA, aB, IM_COL32(13, 33, 55, 255), 9.0F);
         pDraw->AddLine(aA, aB, IM_COL32(255, 218, 83, 255), 4.0F);
         float const flLength = std::hypot(vecPoints[u][0] - vecPoints[u - 1][0],
            vecPoints[u][2] - vecPoints[u - 1][2]);
         if(flRemaining > 0.0F) {
            float const flT = flLength > 0.0F ? std::min(flRemaining / flLength, 1.0F) : 1.0F;
            aAgent = { aA.x + (aB.x - aA.x) * flT, aA.y + (aB.y - aA.y) * flT };
            flRemaining -= flLength;
         }
      }
      pDraw->AddCircleFilled(Project(vecPoints.front()), 9.0F, IM_COL32(80, 240, 172, 255));
      pDraw->AddCircleFilled(Project(vecPoints.back()), 9.0F, IM_COL32(255, 104, 142, 255));
      pDraw->AddCircleFilled(aAgent, 12.0F, IM_COL32(255, 255, 255, 255));
      pDraw->AddCircleFilled(aAgent, 7.0F, IM_COL32(56, 116, 255, 255));
   }
   pDraw->PopClipRect();
}

bool Verify() {
   RecastField const theLow = BuildField(15.0F, 1.3F);
   RecastField const theHigh = BuildField(75.0F, 1.3F);
   bool const bMesh = theLow.iTotalTriangles == 8000 &&
                      theHigh.iTotalTriangles == theLow.iTotalTriangles;
   bool const bLowRaster = theLow.iCells > 0;
   bool const bHighRaster = theHigh.iCells > 0;
   bool const bSlopeResponse =
      theLow.iWalkableTriangles > 0 &&
      theHigh.iWalkableTriangles > theLow.iWalkableTriangles &&
      theHigh.iWalkableTriangles <= theHigh.iTotalTriangles;
   RecastField theRouteField = BuildField(70.0F, 0.5F);
   theRouteField.theRoute = BuildNavigationRoute(theRouteField.vecVertices,
      theRouteField.vecTriangles, 70.0F, 0.5F, false);
   bool const bDetour = theRouteField.theRoute.bPathComplete &&
      theRouteField.theRoute.vecPoints.size() >= 2;
   // Route samples must follow the detailed navigable surface, rather than
   // presenting only a handful of straight funnel-corner chords.
   bool bSurfaceSampling = bDetour &&
      theRouteField.theRoute.vecPoints.size() >= 40;
   if(bSurfaceSampling) {
      for(std::size_t u = 1; u < theRouteField.theRoute.vecPoints.size(); ++u) {
         auto const& arrPrevious = theRouteField.theRoute.vecPoints[u - 1];
         auto const& arrCurrent = theRouteField.theRoute.vecPoints[u];
         float const flStep = std::hypot(arrCurrent[0] - arrPrevious[0],
            arrCurrent[2] - arrPrevious[2]);
         if(flStep > 0.5F) {
            bSurfaceSampling = false;
            break;
         }
      }
   }
   int const iCorridorTriangles = static_cast<int>(std::count_if(
      theRouteField.theRoute.vecNavigationTriangles.begin(),
      theRouteField.theRoute.vecNavigationTriangles.end(),
      [](NavigationMeshTriangle const& theTriangle) {
         return theTriangle.bCorridor;
      }));
   bool const bNavMeshCorridor = theRouteField.theRoute.iCorridor > 0 &&
      !theRouteField.theRoute.vecNavigationTriangles.empty() &&
      iCorridorTriangles > 0 &&
      iCorridorTriangles <= static_cast<int>(
         theRouteField.theRoute.vecNavigationTriangles.size());
   // Exercise the real oneTBB request-coalescing path without creating
   // a graphics context. The last revision must win rapid UI-style edits.
   bool bAsync=false;
   std::uint64_t uExpected {};
   {
      AsyncNavigationBuild theComputer;
      (void)theComputer.RequestBuild(70.0F,0.5F,true);
      (void)theComputer.RequestBuild(15.0F,1.3F,true);
      uExpected=theComputer.RequestBuild(70.0F,0.5F,false);
      auto const theDeadline=std::chrono::steady_clock::now()+
         std::chrono::seconds {45};
      while(std::chrono::steady_clock::now()<theDeadline && !bAsync) {
         if(std::optional<AsyncNavigationBuild::Result> optResult=
               theComputer.TakeCompleted()) {
            if(optResult->uRevision==uExpected) {
               bAsync=optResult->strError.empty() &&
                  optResult->pField &&
                  optResult->pField->theRoute.bPathComplete &&
                  optResult->pField->theRoute.vecPoints.size()>=2;
               break;
            }
         }
         std::this_thread::sleep_for(std::chrono::milliseconds {10});
      }
   }
   bool const bPassed = bMesh && bLowRaster && bHighRaster &&
      bSlopeResponse && bDetour && bSurfaceSampling && bNavMeshCorridor &&
      bAsync;
   std::println("SHOWCASE|CHECK|mesh-topology|{}|trianglesLow={} trianglesHigh={} expected=8000",
      bMesh ? "PASS" : "FAIL", theLow.iTotalTriangles, theHigh.iTotalTriangles);
   std::println("SHOWCASE|CHECK|low-slope-raster|{}|spans={} threshold=nonzero",
      bLowRaster ? "PASS" : "FAIL", theLow.iCells);
   std::println("SHOWCASE|CHECK|high-slope-raster|{}|spans={} threshold=nonzero",
      bHighRaster ? "PASS" : "FAIL", theHigh.iCells);
   std::println("SHOWCASE|CHECK|slope-response|{}|lowWalkable={} highWalkable={} triangles={}",
      bSlopeResponse ? "PASS" : "FAIL", theLow.iWalkableTriangles,
      theHigh.iWalkableTriangles, theHigh.iTotalTriangles);
   std::println("SHOWCASE|CHECK|detour-route|{}|polygons={} points={} complete={}",
      bDetour ? "PASS" : "FAIL", theRouteField.theRoute.iPolygons,
      theRouteField.theRoute.vecPoints.size(), theRouteField.theRoute.bPathComplete);
   std::println("SHOWCASE|CHECK|detour-mesh-corridor|{}|detailTriangles={} corridorTriangles={} corridorPolygons={}",
      bNavMeshCorridor ? "PASS" : "FAIL",
      theRouteField.theRoute.vecNavigationTriangles.size(),
      iCorridorTriangles, theRouteField.theRoute.iCorridor);
   std::println("SHOWCASE|CHECK|detour-surface-sampling|{}|points={} max-horizontal-step=0.5m",
      bSurfaceSampling ? "PASS" : "FAIL",
      theRouteField.theRoute.vecPoints.size());
   std::println("SHOWCASE|CHECK|onetbb-recast-latest|{}|latestRevision={}",
      bAsync?"PASS":"FAIL",uExpected);
   std::println("SHOWCASE|RESULT|{}|Recast rasterization and Detour surface pathfinding",
                bPassed ? "PASS" : "FAIL");
   return bPassed;
}

/**
\brief Presents the native Recast/Detour scene with a collapsible control drawer.
\details The hamburger toggle is anchored in a compact top toolbar. The entire
   remaining view becomes an interactive image when settings are hidden;
   controls and the viewport never share an invisible interaction region.
   Hardware Mesa backends support DPI-aware 100/150/200% rendering, while
   Softpipe retains the separately scheduled bounded preview.
\param theDriver Selected managed Mesa backend.
\param theAdapter Selected hardware adapter preference.
\returns Nothing.
\throw std::exception On native renderer, SDL or Recast failure.
*/
void Interactive(tensor_nebula::MesaDriver const theDriver,
   tensor_nebula::PreferredAdapter const theAdapter) {
   OpenGLShowcase aApp {"BuildEngine | NAVIGATION REACTOR - Mesa Expedition",
      ADECC_MESA_OPENGL_DLL,1540,900};
   bool const bSoftware=theDriver==tensor_nebula::MesaDriver::softpipe;
   std::unique_ptr<TerrainGL> pUiRenderer;
   std::unique_ptr<adecc::graphics::GpuPassTimer> pUiGpuTimer;
   std::optional<SoftpipeNavigationRenderer> optSoftware;
   if(bSoftware)
      optSoftware.emplace(aApp.Window());
   else {
      pUiRenderer=std::make_unique<TerrainGL>();
      pUiGpuTimer=std::make_unique<adecc::graphics::GpuPassTimer>();
   }
   adecc::graphics::MesaBackendControls aBackendControls(theDriver,theAdapter);
   std::string const strActualRenderer=tensor_nebula::ActualOpenGLRenderer();
   std::string const strGLVersion=aApp.VersionString();

   float flSlope=70.0F;
   float flRelief=0.50F;
   bool bObstacle=true;
   bool bDisplayedObstacle=true;
   bool bAnimate=true;
   bool bView3D=true;
   bool bWireframe=false;
   bool bShowNavMesh=true;
   bool bShowCorridor=true;
   bool bShowSettings=true;
   int iResolutionChoice=0;
   constexpr std::array<float,3> arrHardwareScales {1.0F,1.5F,2.0F};
   constexpr std::array<char const*,3> arrHardwareLabels {
      "100% / native framebuffer","150% / supersampled",
      "200% / supersampled"
   };

   TerrainCamera theCamera;
   std::shared_ptr<RecastField const> pDisplayedField;
   AsyncNavigationBuild theComputer;
   std::string strRouteError;
   std::uint64_t uLastRequested=theComputer.RequestBuild(flSlope,flRelief,bObstacle);
   std::uint64_t uLastAccepted {};
   bool bPendingChange=false;
   auto theLastRequest=std::chrono::steady_clock::now();
   auto const theStart=std::chrono::steady_clock::now();
   bool bContinue=true;
   bool bFirstSoftwareFrame=true;

   while(bContinue && aApp.Running()) {
      aApp.BeginFrame();
      if(optSoftware && optSoftware->Poll() && bFirstSoftwareFrame) {
         bFirstSoftwareFrame=false;
         std::println("SHOWCASE|INFO|navigation-softpipe-first-frame|ready");
      }
      if(std::optional<AsyncNavigationBuild::Result> optBuilt=
            theComputer.TakeCompleted()) {
         if(!optBuilt->strError.empty()) {
            if(optBuilt->uRevision==uLastRequested)
               strRouteError=optBuilt->strError;
         }
         else if(optBuilt->pField && optBuilt->uRevision>=uLastAccepted) {
            RecastField const& theNew=*optBuilt->pField;
            if(pUiRenderer) {
               pUiRenderer->SetTerrain(theNew.vecVertices,theNew.vecTriangles,
                  theNew.vecArea);
               pUiRenderer->SetRoute(theNew.theRoute.vecPoints);
               pUiRenderer->SetNavigationMesh(
                  theNew.theRoute.vecNavigationTriangles);
            }
            pDisplayedField=std::move(optBuilt->pField);
            bDisplayedObstacle=optBuilt->bObstacle;
            uLastAccepted=optBuilt->uRevision;
            strRouteError.clear();
         }
      }

      ImVec2 const aDisplay=ImGui::GetIO().DisplaySize;
      float const flWindowWidth=std::max(1.0F,aDisplay.x);
      float const flWindowHeight=std::max(1.0F,aDisplay.y);
      constexpr float flToolbarHeight=52.0F;
      constexpr float flMargin=10.0F;
      constexpr float flGutter=8.0F;
      float const flSidebarWidth=bShowSettings?
         std::min(390.0F,std::max(280.0F,flWindowWidth*.31F)):0.0F;
      float const flViewportWidth=std::max(1.0F,
         flWindowWidth-2.0F*flMargin-
         (bShowSettings?flSidebarWidth+flGutter:0.0F));
      float const flViewportHeight=std::max(1.0F,
         flWindowHeight-flToolbarHeight-2.0F*flMargin);
      ImVec2 const aViewportOrigin {flMargin,flToolbarHeight+flMargin};
      ImVec2 const aViewportSize {flViewportWidth,flViewportHeight};

      ImGui::SetNextWindowPos({0.0F,0.0F});
      ImGui::SetNextWindowSize(aDisplay);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2 {0.0F,0.0F});
      ImGui::Begin("NAVIGATION REACTOR",nullptr,
         ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
         ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings|
         ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
      ImGui::PopStyleVar();
      ImDrawList* const pDraw=ImGui::GetWindowDrawList();

      // The menu is a real ImGui input surface, with three native strokes.
      // Its location is fixed in the upper-right corner even when hidden.
      pDraw->AddRectFilled({0.0F,0.0F},
         {flWindowWidth,flToolbarHeight},IM_COL32(8,21,39,255));
      pDraw->AddText(ImVec2 {flMargin+9.0F,17.0F},
         IM_COL32(118,234,231,255),
         "NAVIGATION REACTOR / DETOUR EXPEDITION");
      ImVec2 const aMenuOrigin {flWindowWidth-58.0F,8.0F};
      ImGui::SetCursorScreenPos(aMenuOrigin);
      if(ImGui::InvisibleButton("##navigation-settings-toggle",
         ImVec2 {46.0F,36.0F}))
         bShowSettings=!bShowSettings;
      ImVec2 const aMenuMin=ImGui::GetItemRectMin();
      ImVec2 const aMenuMax=ImGui::GetItemRectMax();
      pDraw->AddRectFilled(aMenuMin,aMenuMax,
         ImGui::IsItemHovered()?
            IM_COL32(48,97,125,255):IM_COL32(26,55,80,255),
         6.0F);
      for(int iLine=0;iLine<3;++iLine) {
         float const flY=aMenuMin.y+11.0F+7.0F*iLine;
         pDraw->AddLine(
            {aMenuMin.x+12.0F,flY},{aMenuMin.x+34.0F,flY},
            IM_COL32(226,247,248,255),2.5F);
      }
      if(ImGui::IsItemHovered())
         ImGui::SetTooltip("%s settings",bShowSettings?"Hide":"Show");

      // One and only one item owns the full scene area. DrawImage via the
      // native draw list instead of adding another ImGui item above the
      // capture rectangle: no mouse action leaks into settings or toolbar.
      ImGui::SetCursorScreenPos(aViewportOrigin);
      ImGui::InvisibleButton("##navigation-viewport",aViewportSize,
         ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
      bool const bViewportHovered=ImGui::IsItemHovered();
      bool const bViewportActive=ImGui::IsItemActive();
      if(bView3D) {
         ImGuiIO const& aIO=ImGui::GetIO();
         if(bViewportHovered && bViewportActive &&
            (ImGui::IsMouseDragging(ImGuiMouseButton_Left) ||
             ImGui::IsMouseDragging(ImGuiMouseButton_Right))) {
            theCamera.flAzimuth+=aIO.MouseDelta.x*0.007F;
            theCamera.flElevation=std::clamp(
               theCamera.flElevation+aIO.MouseDelta.y*0.005F,
               0.18F,1.50F);
         }
         if(bViewportHovered && aIO.MouseWheel!=0.0F)
            theCamera.flDistance=std::clamp(
               theCamera.flDistance-aIO.MouseWheel*1.5F,12.0F,48.0F);
      }

      float flPhase=0.0F;
      if(bAnimate) {
         float const flElapsed=std::chrono::duration<float>(
            std::chrono::steady_clock::now()-theStart).count();
         flPhase=std::fmod(flElapsed/16.0F,1.0F);
      }
      ImVec2 const aViewportMax {
         aViewportOrigin.x+aViewportSize.x,
         aViewportOrigin.y+aViewportSize.y
      };
      if(bView3D && pDisplayedField) {
         GLuint uTexture {};
         if(optSoftware)
            uTexture=optSoftware->Texture();
         else {
            ImVec2 const aDpi=ImGui::GetIO().DisplayFramebufferScale;
            float const flScale=arrHardwareScales[
               static_cast<std::size_t>(iResolutionChoice)];
            int const iRenderWidth=std::clamp(
               static_cast<int>(std::ceil(aViewportSize.x*
                  std::max(1.0F,aDpi.x)*flScale)),1,4096);
            int const iRenderHeight=std::clamp(
               static_cast<int>(std::ceil(aViewportSize.y*
                  std::max(1.0F,aDpi.y)*flScale)),1,4096);
            bool const bTimed=pUiGpuTimer->Begin();
            uTexture=pUiRenderer->Render(iRenderWidth,iRenderHeight,
               theCamera,flPhase,bWireframe,bShowNavMesh,bShowCorridor);
            if(bTimed)
               pUiGpuTimer->End();
         }
         if(uTexture)
            pDraw->AddImage(static_cast<ImTextureID>(uTexture),
               aViewportOrigin,aViewportMax,
               ImVec2 {0.0F,1.0F},ImVec2 {1.0F,0.0F});
         else {
            pDraw->AddRectFilled(aViewportOrigin,aViewportMax,
               IM_COL32(6,13,28,255));
            pDraw->AddText(
               {aViewportOrigin.x+24.0F,aViewportOrigin.y+24.0F},
               IM_COL32(190,222,230,255),
               "Softpipe: preparing the first native terrain image...");
         }
      }
      else if(pDisplayedField) {
         DrawField(*pDisplayedField,aViewportOrigin,aViewportSize);
         DrawRoute(*pDisplayedField,aViewportOrigin,aViewportSize,
            flPhase,bDisplayedObstacle);
      }
      else {
         pDraw->AddRectFilled(aViewportOrigin,aViewportMax,
            IM_COL32(6,13,28,255));
         pDraw->AddText(
            {aViewportOrigin.x+24.0F,aViewportOrigin.y+24.0F},
            IM_COL32(190,222,230,255),
            "Building native Recast terrain and Detour route through oneTBB...");
      }
      // Low-profile viewport legend, outside the interaction model.
      pDraw->AddRectFilled(
         {aViewportOrigin.x+9.0F,aViewportMax.y-30.0F},
         {std::min(aViewportOrigin.x+495.0F,aViewportMax.x-4.0F),
            aViewportMax.y-7.0F},IM_COL32(8,21,39,185),5.0F);
      pDraw->AddText(
         {aViewportOrigin.x+17.0F,aViewportMax.y-25.0F},
         IM_COL32(220,238,246,255),
         bView3D?"Drag in scene: orbit   |   Wheel in scene: zoom   |   F11 fullscreen":
            "Recast walkability raster   |   Toggle 3D in settings");
      ImGui::End();

      if(bShowSettings) {
         // Sidebar is a separate ImGui window and is never part of the
         // interactive scene item's hover or active region.
         ImGui::SetNextWindowPos({
            aViewportMax.x+flGutter,aViewportOrigin.y
         });
         ImGui::SetNextWindowSize({
            flSidebarWidth,flViewportHeight
         });
         ImGui::Begin("Navigation settings",nullptr,
            ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|
            ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoCollapse);
         ImGui::TextColored({0.38F,0.91F,0.93F,1.0F},
            "RECAST / DETOUR CONTROL");
         ImGui::TextDisabled("Use the three-line button to hide this panel.");
         if(aBackendControls.Draw(strActualRenderer))
            bContinue=false;
         ImGui::SeparatorText("TERRAIN AND NAVIGATION");
         ImGui::Text("Recast/Detour: %s",
            !pDisplayedField?"preparing":
               (uLastAccepted<uLastRequested||bPendingChange)?"updating":"ready");
         ImGui::TextDisabled("Request #%llu / applied #%llu",
            static_cast<unsigned long long>(uLastRequested),
            static_cast<unsigned long long>(uLastAccepted));
         if(pDisplayedField) {
            ImGui::TextWrapped("Triangles: %d / %d walkable",
               pDisplayedField->iWalkableTriangles,
               pDisplayedField->iTotalTriangles);
            ImGui::Text("Voxel spans: %d",pDisplayedField->iCells);
            ImGui::TextWrapped("Nav polys: %d | Route points: %zu",
               pDisplayedField->theRoute.iPolygons,
               pDisplayedField->theRoute.vecPoints.size());
            ImGui::TextWrapped("Route: %s | Corridor: %d polygons",
               pDisplayedField->theRoute.bPathComplete?
                  "COMPLETE":"NO COMPLETE PATH",
               pDisplayedField->theRoute.iCorridor);
         }
         if(!strRouteError.empty())
            ImGui::TextWrapped("Navigation error: %s",strRouteError.c_str());

         bool bChange=ImGui::SliderFloat("Agent maximum slope",
            &flSlope,5.0F,80.0F,"%.1f deg");
         bChange=ImGui::SliderFloat("Terrain relief",
            &flRelief,0.20F,1.60F,"%.2fx")||bChange;
         bChange=ImGui::Checkbox("Central obstacle",
            &bObstacle)||bChange;
         bChange=ImGui::Button("REBUILD NAVMESH")||bChange;

         ImGui::SeparatorText("VISUALIZATION");
         ImGui::Checkbox("3D terrain",&bView3D);
         ImGui::Checkbox("Mesh wireframe",&bWireframe);
         ImGui::Checkbox("NavMesh polygons",&bShowNavMesh);
         ImGui::Checkbox("Detour corridor",&bShowCorridor);
         ImGui::Checkbox("Animate agent",&bAnimate);

         if(bView3D) {
            ImGui::SliderFloat("Orbit azimuth",&theCamera.flAzimuth,
               -3.14F,3.14F,"%.2f rad");
            ImGui::SliderFloat("Orbit elevation",&theCamera.flElevation,
               0.18F,1.50F,"%.2f rad");
            ImGui::SliderFloat("Camera distance",&theCamera.flDistance,
               12.0F,48.0F,"%.1f");
         }
         ImGui::SeparatorText("RENDER RESOLUTION");
         if(bSoftware) {
            ImGui::TextWrapped(
               "Softpipe CPU reference: up to 320 x 180 preview pixels.");
         }
         else {
            ImGui::Combo("Hardware scale",&iResolutionChoice,
               arrHardwareLabels.data(),
               static_cast<int>(arrHardwareLabels.size()));
            ImGui::TextWrapped(
               "100%% uses display framebuffer pixels; 150/200%% "
               "supersamples the real scene. The FBO is capped at 4096 "
               "pixels per axis.");
         }
         ImGui::Text("GL average (last 64): %.3f ms",
            optSoftware?optSoftware->AverageMilliseconds():
               pUiGpuTimer->AverageMilliseconds());
         ImGui::TextWrapped("Actual renderer: %s",
            strActualRenderer.c_str());
         ImGui::TextDisabled("OpenGL runtime: %s",
            strGLVersion.c_str());
         ImGui::TextDisabled("F1 About | F11 Fullscreen");
         ImGui::End();

         bPendingChange=bChange||bPendingChange;
      }

      auto const theRequestNow=std::chrono::steady_clock::now();
      if(bPendingChange &&
         theRequestNow-theLastRequest>=std::chrono::milliseconds {85}) {
         uLastRequested=theComputer.RequestBuild(flSlope,flRelief,bObstacle);
         theLastRequest=theRequestNow;
         bPendingChange=false;
      }
      if(optSoftware)
         adecc::graphics::UpdateGpuCaption(aApp.Window(),
            "Navigation Reactor / Mesa Expedition",theDriver,
            optSoftware->AverageMilliseconds());
      else
         adecc::graphics::UpdateGpuCaption(aApp.Window(),
            "Navigation Reactor / Mesa Expedition",theDriver,
            *pUiGpuTimer);
      aApp.EndFrame();
      if(optSoftware && pDisplayedField && bView3D &&
         bContinue && aApp.Running()) {
         (void)optSoftware->Queue(pDisplayedField,uLastAccepted,
            theCamera,flPhase,bWireframe,bShowNavMesh,bShowCorridor,
            static_cast<int>(aViewportSize.x),
            static_cast<int>(aViewportSize.y));
      }
   }
}
}

int main(int const iArgc, char const* const* const pszArgv) {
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
            throw std::invalid_argument {"Unsupported Navigation Reactor argument"};
      }
      if(bVerify)
         return Verify()?0:1;
      tensor_nebula::SelectMesaBackend(theDriver,theAdapter);
      if(bVerifyGL) {
         OpenGLShowcase aGL { "Navigation Reactor GPU Verification",
            ADECC_MESA_OPENGL_DLL, 640, 480 };
         TerrainGL theRenderer;
         RecastField const theField = BuildField(70.0F, 0.5F);
         theRenderer.SetTerrain(theField.vecVertices, theField.vecTriangles, theField.vecArea);
         NavigationRoute const theRoute = BuildNavigationRoute(
            theField.vecVertices, theField.vecTriangles, 70.0F, 0.5F, false);
         theRenderer.SetNavigationMesh(theRoute.vecNavigationTriangles);
         theRenderer.SetRoute(theRoute.vecPoints);
         GLuint const uTexture = theRenderer.Render(640, 480, TerrainCamera {}, 0.0F, false);
         bool const bValid = uTexture != 0 && theRoute.bPathComplete &&
            !theRoute.vecNavigationTriangles.empty() && glGetError() == GL_NO_ERROR;
         std::println("SHOWCASE|CHECK|mesa-gpu|{}|OpenGL={} texture={}",
            bValid ? "PASS" : "FAIL", aGL.VersionString(), uTexture);
         std::println("SHOWCASE|RESULT|{}|Managed Mesa GL context and terrain render",
            bValid ? "PASS" : "FAIL");
         return bValid ? 0 : 1;
      }
      Interactive(theDriver,theAdapter);
      return 0;
   }
   catch(std::exception const& theException) {
      std::println(stderr, "SHOWCASE|ERROR|{}", theException.what());
      return 2;
   }
}
