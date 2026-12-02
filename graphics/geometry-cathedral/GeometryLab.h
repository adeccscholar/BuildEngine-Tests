// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
#include <CGAL/Exact_predicates_inexact_constructions_kernel.h>
#include <CGAL/Delaunay_triangulation_2.h>
#include <CGAL/convex_hull_2.h>
#include <CGAL/convex_hull_3.h>
#include <CGAL/Surface_mesh.h>
#include <CGAL/Polygon_mesh_processing/measure.h>
#include <CGAL/Polygon_mesh_processing/triangulate_faces.h>
#include <CGAL/boost/graph/helpers.h>
#include <CGAL/squared_distance_2.h>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <oneapi/tbb/parallel_for.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

namespace cathedral {
using Kernel=CGAL::Exact_predicates_inexact_constructions_kernel;
using Point2=Kernel::Point_2;
using Point3=Kernel::Point_3;
using Mesh=CGAL::Surface_mesh<Point3>;
using Delaunay=CGAL::Delaunay_triangulation_2<Kernel>;

struct Vec3 {
   double x{},y{},z{};
   };
using Triangle=std::array<Vec3,3>;
using Edge=std::array<Vec3,2>;
struct Scene {
   std::vector<Vec3> vecPoints;
   std::vector<Edge> vecEdges,vecDual;
   std::vector<Triangle> vecFaces;
   std::size_t uVertices{},uEdges{},uFaces{};
   double flArea{},flVolume{};
   bool boClosed{};
   std::string strName;
   };

inline Vec3 Convert(Point3 const& aP) {
   return {aP.x(),aP.y(),aP.z()};
   }

/**
\brief Generate reproducible bounded point distributions.
\details oneTBB writes independent slots; no concurrent CGAL mutation.
\param iCount Number of sites.
\param iPattern Distribution index.
\param flPhase Shape parameter.
\returns Planar point set.
\throw std::bad_alloc On allocation failure.
*/
inline std::vector<Point2> MakeSites(int iCount,int iPattern,double flPhase) {
   std::vector<Point2> vecPoints(static_cast<std::size_t>(iCount));
   oneapi::tbb::parallel_for(std::size_t{0},vecPoints.size(),[&](std::size_t uIndex) {
      double const flT=static_cast<double>(uIndex)/iCount;
      double const flAngle=uIndex*2.399963229728653;
      double flRadius=std::sqrt(flT)*2.1;
      double flX=flRadius*std::cos(flAngle),flY=flRadius*std::sin(flAngle);
      if(iPattern==1) {
         double const flA=flT*12.0*std::numbers::pi;
         flX=flRadius*std::cos(flA+flPhase)+.08*std::sin(flAngle);
         flY=flRadius*std::sin(flA+flPhase)+.08*std::cos(flAngle);
         }
      else if(iPattern==2) {
         flX+=.44*std::sin(5*flY+flPhase);
         flY+=.38*std::cos(4*flX-flPhase);
         }
      else {
         flX+=.15*std::sin(flAngle*3+flPhase);
         flY+=.15*std::cos(flAngle*2-flPhase);
         }
      vecPoints[uIndex]=Point2(flX,flY);
      });
   return vecPoints;
   }

/**
\brief Clip a Voronoi line, ray or segment to a rectangular viewport.
\details Parameter intervals preserve unbounded dual edges without fake endpoints.
\param aStart Origin of the parametric line.
\param aDir Direction vector.
\param flLo Lower parameter bound.
\param flHi Upper parameter bound.
\param aEdge Resulting finite segment.
\returns True when the segment intersects the laboratory bounds.
\throw Nothing.
*/
inline bool ClipDual(Vec3 aStart,Vec3 aDir,double flLo,double flHi,Edge& aEdge) {
   auto const Clip=[&](double flP,double flD) -> bool {
      if(std::abs(flD)<1.e-12)return std::abs(flP)<=3.0;
      double flA=(-3.0-flP)/flD,flB=(3.0-flP)/flD;
      if(flA>flB)std::swap(flA,flB);
      flLo=std::max(flLo,flA);flHi=std::min(flHi,flB);
      return flLo<=flHi;
      };
   if(!Clip(aStart.x,aDir.x)||!Clip(aStart.y,aDir.y))return false;
   aEdge={Vec3{aStart.x+flLo*aDir.x,aStart.y+flLo*aDir.y,0},
      Vec3{aStart.x+flHi*aDir.x,aStart.y+flHi*aDir.y,0}};
   return true;
   }

/**
\brief Build the actual Delaunay primal, Voronoi dual and convex boundary.
\details All topology is calculated by CGAL; dual rays are clipped for display.
\param vecSites Source planar sites.
\returns Immutable planar geometry snapshot.
\throw std::bad_alloc On allocation failure.
*/
inline Scene MakePlanar(std::vector<Point2> const& vecSites) {
   Scene aScene;
   aScene.strName="Delaunay / Voronoi";
   for(auto const& aP:vecSites)aScene.vecPoints.push_back({aP.x(),aP.y(),0});
   Delaunay aTri(vecSites.begin(),vecSites.end());
   if(aTri.dimension()!=2)return aScene;
   aScene.uVertices=aTri.number_of_vertices();
   for(auto it=aTri.finite_faces_begin();it!=aTri.finite_faces_end();++it) {
      Triangle aFace;
      for(int i=0;i<3;++i) {
         auto const& aP=it->vertex(i)->point();
         aFace[i]={aP.x(),aP.y(),0};
         }
      aScene.vecFaces.push_back(aFace);
      }
   for(auto it=aTri.finite_edges_begin();it!=aTri.finite_edges_end();++it) {
      auto const aSegment=aTri.segment(*it);
      aScene.vecEdges.push_back({Vec3{aSegment.source().x(),aSegment.source().y(),0},
         Vec3{aSegment.target().x(),aSegment.target().y(),0}});
      Edge aEdge{};
      CGAL::Object const aDual=aTri.dual(*it);
      auto const Add=[&](Point2 const& aP,Kernel::Vector_2 const& aV,
         double flLo,double flHi) {
         if(ClipDual({aP.x(),aP.y(),0},{aV.x(),aV.y(),0},flLo,flHi,aEdge))
            aScene.vecDual.push_back(aEdge);
         };
      if(auto pSegment=CGAL::object_cast<Kernel::Segment_2>(&aDual))
         Add(pSegment->source(),pSegment->to_vector(),0,1);
      else if(auto pRay=CGAL::object_cast<Kernel::Ray_2>(&aDual))
         Add(pRay->source(),pRay->to_vector(),0,1.e20);
      else if(auto pLine=CGAL::object_cast<Kernel::Line_2>(&aDual))
         Add(pLine->point(0),pLine->to_vector(),-1.e20,1.e20);
      }
   aScene.uEdges=aScene.vecEdges.size();aScene.uFaces=aScene.vecFaces.size();
   std::vector<Point2> vecHull;
   CGAL::convex_hull_2(vecSites.begin(),vecSites.end(),std::back_inserter(vecHull));
   for(std::size_t u=0;u<vecHull.size();++u) {
      auto const& a=vecHull[u];auto const& b=vecHull[(u+1)%vecHull.size()];
      aScene.flArea+=a.x()*b.y()-b.x()*a.y();
      }
   aScene.flArea=std::abs(aScene.flArea)*.5;
   return aScene;
   }

/**
\brief Convert a triangulated CGAL surface mesh into renderable evidence.
\param aMesh Native surface mesh.
\returns Faces, edges, topology, area and volume when closed.
\throw std::runtime_error On invalid geometry.
*/
inline Scene ReadMesh(Mesh const& aMesh) {
   Scene aScene;
   aScene.uVertices=aMesh.number_of_vertices();
   aScene.uEdges=aMesh.number_of_edges();
   aScene.uFaces=aMesh.number_of_faces();
   aScene.boClosed=CGAL::is_closed(aMesh);
   for(auto aVertex:aMesh.vertices())aScene.vecPoints.push_back(Convert(aMesh.point(aVertex)));
   for(auto aEdge:aMesh.edges()) {
      auto const aHalf=aMesh.halfedge(aEdge);
      aScene.vecEdges.push_back({Convert(aMesh.point(aMesh.source(aHalf))),
         Convert(aMesh.point(aMesh.target(aHalf)))});
      }
   for(auto aFace:aMesh.faces()) {
      Triangle aTriangle;int iIndex=0;
      for(auto aVertex:CGAL::vertices_around_face(aMesh.halfedge(aFace),aMesh)) {
         if(iIndex<3)aTriangle[iIndex]=Convert(aMesh.point(aVertex));
         ++iIndex;
         }
      if(iIndex!=3)throw std::runtime_error("Expected a triangulated CGAL mesh");
      aScene.vecFaces.push_back(aTriangle);
      }
   if(!aScene.vecFaces.empty()) {
      aScene.flArea=CGAL::to_double(CGAL::Polygon_mesh_processing::area(aMesh));
      if(aScene.boClosed)aScene.flVolume=std::abs(CGAL::to_double(
         CGAL::Polygon_mesh_processing::volume(aMesh)));
      }
   return aScene;
   }

/**
\brief Compute a 3D convex hull of a sculpted Fibonacci sphere point cloud.
\param iCount Number of input points.
\param flPhase Radial deformation.
\returns Triangular convex polyhedron plus its original input points.
\throw std::runtime_error On invalid geometry.
*/
inline Scene MakeSpatial(int iCount,double flPhase) {
   std::vector<Point3> vecPoints(static_cast<std::size_t>(iCount));
   oneapi::tbb::parallel_for(std::size_t{0},vecPoints.size(),[&](std::size_t u) {
      double const flZ=1.0-2.0*(u+.5)/iCount;
      double const flR=std::sqrt(std::max(0.0,1-flZ*flZ));
      double const flA=u*2.399963229728653;
      double const flShape=1.6+.38*std::sin(5*flA+flPhase)*flR+
         .18*std::cos(9*flZ-flPhase);
      vecPoints[u]=Point3(flShape*flR*std::cos(flA),flShape*flR*std::sin(flA),flShape*flZ);
      });
   Mesh aMesh;
   CGAL::convex_hull_3(vecPoints.begin(),vecPoints.end(),aMesh);
   Scene aScene=ReadMesh(aMesh);
   aScene.strName="Crystal convex hull";
   aScene.vecPoints.clear();
   for(auto const& aP:vecPoints)aScene.vecPoints.push_back(Convert(aP));
   return aScene;
   }

/**
\brief Import real model triangles and preserve mesh topology.
\details Assimp performs triangulation, vertex joining and scene transforms.
   CGAL analyzes the accepted oriented triangle surface separately.
\param aImported Native imported Assimp scene.
\returns Renderable triangles and accepted CGAL topology.
\throw std::runtime_error On missing or unsupported mesh data.
*/
inline Scene ImportScene(aiScene const& aImported) {
   Mesh aMesh;
   Scene aScene;
   aScene.strName="Assimp model explorer";
   for(unsigned uMesh=0;uMesh<aImported.mNumMeshes;++uMesh) {
      auto const* pMesh=aImported.mMeshes[uMesh];
      if(!pMesh)continue;
      std::vector<Mesh::Vertex_index> vecVertices;
      vecVertices.reserve(pMesh->mNumVertices);
      for(unsigned u=0;u<pMesh->mNumVertices;++u) {
         auto const& aP=pMesh->mVertices[u];
         vecVertices.push_back(aMesh.add_vertex(Point3(aP.x,aP.y,aP.z)));
         aScene.vecPoints.push_back({aP.x,aP.y,aP.z});
         }
      for(unsigned u=0;u<pMesh->mNumFaces;++u) {
         auto const& aFace=pMesh->mFaces[u];
         if(aFace.mNumIndices!=3)continue;
         auto const i=aFace.mIndices[0],j=aFace.mIndices[1],k=aFace.mIndices[2];
         if(i>=vecVertices.size()||j>=vecVertices.size()||k>=vecVertices.size())continue;
         Triangle aTriangle;
         for(int n=0;n<3;++n) {
            auto const& aP=pMesh->mVertices[aFace.mIndices[n]];
            aTriangle[n]={aP.x,aP.y,aP.z};
            }
         aScene.vecFaces.push_back(aTriangle);
         for(int n=0;n<3;++n)aScene.vecEdges.push_back({aTriangle[n],aTriangle[(n+1)%3]});
         aMesh.add_face(vecVertices[i],vecVertices[j],vecVertices[k]);
         }
      }
   if(aScene.vecFaces.empty())throw std::runtime_error("No triangular model geometry");
   Scene const aTopology=ReadMesh(aMesh);
   aScene.uVertices=aTopology.uVertices;aScene.uEdges=aTopology.uEdges;
   aScene.uFaces=aTopology.uFaces;
   aScene.boClosed=aTopology.boClosed && aTopology.uFaces==aScene.vecFaces.size();
   aScene.flArea=aTopology.flArea;
   aScene.flVolume=aScene.boClosed?aTopology.flVolume:0;
   return aScene;
   }

inline Scene LoadModel(std::string const& strPath) {
   Assimp::Importer aImporter;
   constexpr unsigned uFlags=aiProcess_Triangulate|aiProcess_JoinIdenticalVertices|
      aiProcess_PreTransformVertices|aiProcess_SortByPType;
   aiScene const* pScene=nullptr;
   if(strPath.empty()) {
      // A procedural architectural OBJ with joined triangular surfaces.
      // Every vertex and face is actually imported through Assimp.
      std::string strObj;
      constexpr int iRings=23,iSides=48;
      for(int i=0;i<iRings;++i) {
         double const flZ=-2.3+4.6*i/(iRings-1);
         double const flR=.65+.35*std::cos(flZ*1.7)+.62*std::exp(-flZ*flZ);
         for(int j=0;j<iSides;++j) {
            double const flA=2*std::numbers::pi*j/iSides;
            double const flRib=flR*(1+.15*std::cos(8*flA+flZ));
            strObj+="v "+std::to_string(flRib*std::cos(flA))+" "+
               std::to_string(flZ)+" "+std::to_string(flRib*std::sin(flA))+"\n";
            }
         }
      for(int i=0;i<iRings-1;++i)for(int j=0;j<iSides;++j) {
         int const a=1+i*iSides+j,b=1+i*iSides+(j+1)%iSides,c=a+iSides,d=b+iSides;
         strObj+="f "+std::to_string(a)+" "+std::to_string(c)+" "+std::to_string(b)+"\n";
         strObj+="f "+std::to_string(b)+" "+std::to_string(c)+" "+std::to_string(d)+"\n";
         }
      pScene=aImporter.ReadFileFromMemory(strObj.data(),strObj.size(),uFlags,"obj");
      }
   else pScene=aImporter.ReadFile(strPath,uFlags);
   if(!pScene)throw std::runtime_error(aImporter.GetErrorString());
   return ImportScene(*pScene);
   }
}
