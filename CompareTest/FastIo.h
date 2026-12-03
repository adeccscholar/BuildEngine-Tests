// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
#include "MyProcess.h"
#include <adecc/cpp_buildengine_libs/parallel_file_io_tbb.h>
#include <adecc/cpp_buildengine_libs/mapped_file_boost.h>
#include <adecc/cpp_buildengine_libs/file_descriptor_boost.h>
#include <adecc/cpp_buildengine_libs/parallel_filesystem_boost_tbb.h>
#include <adecc/cpp_domain/text_blocks.h>
#include <file_range.h>
#include <numeric>
#include <adecc/cpp_domain/text_format.h>
#include <oneapi/tbb/enumerable_thread_specific.h>
#include <chrono>
#include <cstdint>
#include <span>

namespace compare_fast {
   namespace bfs=boost::filesystem;
   using adecc::buildengine::ToBoostPath;
   using adecc::buildengine::ToStandardPath;

   inline oneapi::tbb::task_arena& FilesystemArena() {
      static auto aArena=adecc::buildengine::MakeFilesystemArena(COMPARE_FILESYSTEM_CONCURRENCY);
      return aArena;
      }

   inline void DeleteDirectoryFast(fs::path const& aPath) {
      adecc::buildengine::DeleteChildTreesBoost(ToBoostPath(aPath),FilesystemArena());
      }

   /// \brief Append ASCII padding with the original field-width semantics.
   inline void AppendPadding(std::string& strBuffer,std::size_t uWidth,std::size_t uUsed) {
      if(uWidth>uUsed) strBuffer.append(uWidth-uUsed,' ');
      }

   /// \brief Write the full or filtered report with historical CP1252 bytes.
   /// \details Full and partial reports intentionally have different padding formulas.
   template<bool Partial,class Iterator>
   void WriteReport(Iterator aFirst,Iterator aLast,fs::path const& aPath) {
      auto const uCount=static_cast<std::size_t>(aLast-aFirst);
      auto const uBlocks=std::min<std::size_t>(std::max<std::size_t>(1,uCount),
         std::max(1u,std::thread::hardware_concurrency()));
      std::vector<std::string> vecBuffers(uBlocks);
      adecc::buildengine::ParallelIndices(uBlocks,[&](std::size_t uI) {
         auto& strBuffer=vecBuffers[uI];
         auto const uBegin=uCount*uI/uBlocks;
         auto const uEnd=uCount*(uI+1)/uBlocks;
         strBuffer.reserve((uEnd-uBegin)*172u);
         for(std::size_t uRow=uBegin;uRow<uEnd;++uRow) {
            auto const& [aAddress,aResult]=aFirst[uRow];
            auto const uCity=aAddress.City().size()+aAddress.District().size();
            auto const uStreet=aAddress.Street().size();
            auto const uNumber=aAddress.StreetNumber().size();
            if(uCity>70 || uStreet>64 || (Partial && uNumber>64-uStreet))
               throw std::runtime_error("Report field width exceeded");
            strBuffer.append(aAddress.ZipCode()).append(" ").append(aAddress.City())
               .append(" - ").append(aAddress.District()).append(",");
            AppendPadding(strBuffer,70,uCity);
            strBuffer.append(" ").append(aAddress.Street()).append(" ").append(aAddress.StreetNumber());
            if constexpr(Partial) AppendPadding(strBuffer,64,uStreet+uNumber);
            else {
               // std::format string width may differ from byte length for a
               // non-ASCII number field. Preserve its exact legacy semantics.
               if(std::ranges::all_of(aAddress.StreetNumber(),[](unsigned char ch){return ch<128;}))
                  AppendPadding(strBuffer,64-uStreet,uNumber);
               else {
                  strBuffer.resize(strBuffer.size()-uNumber);
                  std::format_to(std::back_inserter(strBuffer),"{:<{}}",aAddress.StreetNumber(),64-uStreet);
                  }
               }
            strBuffer.push_back('=');
            adecc::domain::AppendGroupedFixed(strBuffer,aResult.first,3);
            strBuffer.append("m / ");
            adecc::domain::AppendGroupedFixed(strBuffer,aResult.second,3);
            strBuffer.append("\260\r\n");
            }
         });
      if constexpr(Partial) {
         boost::iostreams::file_descriptor aDevice;
         adecc::buildengine::OpenBinarySink(aDevice,ToBoostPath(aPath));
         for(auto const& strBuffer:vecBuffers)
            adecc::buildengine::WriteExactBytes(aDevice,strBuffer);
         aDevice.close();
         }
      else adecc::buildengine::WriteMappedBuffers(aPath,vecBuffers);
      }

   /// \brief Load independent street files without per-record index allocation.
   template<std::floating_point T>
   void ReadDirectoryFast(fs::path const& aRoot,data_vector<T>& vecData) {
      struct Source {
         bfs::path aPath;
         std::string strCity,strUnit,strDistrict,strStreet,strContent;
         std::size_t uCount{};
         };
      // Discover district directories first, then enumerate independent
      // street-file sets in parallel. Each task owns its output vector.
      struct District {
         bfs::path aPath;
         std::string strCity,strUnit,strDistrict;
         };
      std::vector<District> vecDistricts;
      for(auto const& aCity:bfs::directory_iterator(ToBoostPath(aRoot))) if(bfs::is_directory(aCity.status()))
         for(auto const& aUnit:bfs::directory_iterator(aCity.path())) if(bfs::is_directory(aUnit.status()))
            for(auto const& aDistrict:bfs::directory_iterator(aUnit.path())) if(bfs::is_directory(aDistrict.status()))
               vecDistricts.push_back({aDistrict.path(),aCity.path().stem().string(),
                  aUnit.path().stem().string(),aDistrict.path().stem().string()});
      std::vector<std::vector<Source>> vecGroups(vecDistricts.size());
      adecc::buildengine::ParallelIndices(vecDistricts.size(),[&](std::size_t uI) {
         auto const& aDistrict=vecDistricts[uI];
         auto& vecGroup=vecGroups[uI];
         for(auto const& aFile:bfs::directory_iterator(aDistrict.aPath)) if(bfs::is_regular_file(aFile.status()))
            vecGroup.push_back({aFile.path(),aDistrict.strCity,aDistrict.strUnit,
               aDistrict.strDistrict,aFile.path().stem().string(),{},0});
         });
      std::size_t uFiles=0;
      for(auto const& vecGroup:vecGroups) uFiles+=vecGroup.size();
      std::vector<Source> vecSources;
      vecSources.reserve(uFiles);
      for(auto& vecGroup:vecGroups)
         for(auto& aSource:vecGroup) vecSources.push_back(std::move(aSource));
      oneapi::tbb::enumerable_thread_specific<boost::iostreams::file_descriptor> aReaders;
      oneapi::tbb::parallel_for(oneapi::tbb::blocked_range<std::size_t>(0,vecSources.size(),COMPARE_FILE_GRAIN),
         [&](auto const& aRange) {
         auto& aDevice=aReaders.local();
         for(std::size_t uI=aRange.begin();uI<aRange.end();++uI) {
         auto& aSource=vecSources[uI];
         adecc::buildengine::OpenBinarySource(aDevice,aSource.aPath);
         auto const uSize=adecc::buildengine::RewindAndGetSize(aDevice);
         adecc::buildengine::ReadExactBytes(aDevice,aSource.strContent,uSize);
         aDevice.close();
         aSource.uCount=adecc::domain::CountLines(aSource.strContent);
         }
         });
      std::vector<std::size_t> vecOffsets(vecSources.size()+1);
      for(std::size_t uI=0;uI<vecSources.size();++uI) vecOffsets[uI+1]=vecOffsets[uI]+vecSources[uI].uCount;
      vecData.clear();
      vecData.resize(vecOffsets.back());
      adecc::buildengine::ParallelIndices(vecSources.size(),[&](std::size_t uI) {
         auto const& aSource=vecSources[uI];
         std::size_t uRow=vecOffsets[uI];
         adecc::domain::ForEachLine<false>(aSource.strContent,[&](std::string_view svLine) {
            auto& [aAddress,aResult]=vecData[uRow++];
            aAddress.City(aSource.strCity);
            aAddress.UrbanUnit(aSource.strUnit);
            aAddress.District(aSource.strDistrict);
            aAddress.Street(aSource.strStreet);
            std::size_t uField=0;
            for(auto const& aField:std::ranges::split_view(svLine,std::string_view{";"})) {
               std::string_view const sv{aField.begin(),aField.end()};
               switch(uField++) {
                  case 0:aAddress.StreetNumber(sv);break;
                  case 1:aAddress.ZipCode(sv);break;
                  case 2:aAddress.UrbanUnitOld(sv);break;
                  case 3:aAddress.Latitude(sv);break;
                  case 4:aAddress.Longitude(sv);break;
                  case 5:fast_float::from_chars(sv.data(),sv.data()+sv.size(),aResult.first);break;
                  case 6:fast_float::from_chars(sv.data(),sv.data()+sv.size(),aResult.second);break;
                  default:throw std::runtime_error("Too many directory record fields");
                  }
               }
            if(uField!=7) throw std::runtime_error("Missing directory record fields");
            });
         if(uRow!=vecOffsets[uI+1]) throw std::logic_error("Directory line count mismatch");
         });
      }

   /// \brief Phase statistics for one directory output operation.
   /// \details Wall-clock phases and summed worker durations are distinct.
   struct DirectoryWriteStats {
      using clock_ty=std::chrono::steady_clock;
      using duration_ty=clock_ty::duration;
      duration_ty aSort{},aGroup{},aPaths{},aCreate{},aOutput{};
      duration_ty aSerialize{},aOpen{},aWrite{},aClose{};
      std::size_t uFiles{},uDirectories{},uBytes{};
      };

   inline double Milliseconds(DirectoryWriteStats::duration_ty aDuration) {
      return std::chrono::duration<double,std::milli>(aDuration).count();
      }

template <typename ty>
   requires std::floating_point<ty>
inline void WriteDirectoryFast(
   fs::path const& strPath,
   data_vector<ty>& vData,DirectoryWriteStats& aStats) {
   using clock_ty=DirectoryWriteStats::clock_ty;
   aStats={};
   using iterator_ty=typename data_vector<ty>::const_iterator;

   struct directory_group {
      iterator_ty first;
      iterator_ty last;
      bfs::path file;
   };

   static constexpr auto compare = [](auto const& lhs, auto const& rhs) noexcept {
      auto const& left = lhs.first;
      auto const& right = rhs.first;

      if (auto const cmp = left.City() <=> right.City(); cmp != 0) [[unlikely]] {
         return cmp < 0;
         }

      if (auto const cmp = left.UrbanUnit() <=> right.UrbanUnit(); cmp != 0) [[unlikely]] {
         return cmp < 0;
         }

      if (auto const cmp = left.District() <=> right.District(); cmp != 0) [[unlikely]] {
         return cmp < 0;
         }

      if (auto const cmp = left.Street() <=> right.Street(); cmp != 0) {
         return cmp < 0;
         }

      if (auto const cmp = left.StreetNumberValue() <=> right.StreetNumberValue(); cmp != 0) {
         return cmp < 0;
         }

      if (auto const cmp = left.StreetNumberSuffix() <=> right.StreetNumberSuffix(); cmp != 0) {
         return cmp < 0;
         }

      return left.ZipCode() < right.ZipCode();
      };

   if(vData.empty()) return;
   auto aStart=clock_ty::now();
   oneapi::tbb::parallel_sort(vData.begin(),vData.end(),compare);
   aStats.aSort=clock_ty::now()-aStart;
   aStart=clock_ty::now();

   std::vector<directory_group> positions;

   positions.reserve(std::min<std::size_t>(vData.size(), 16'384u));

   bfs::path oldPath;
   std::vector<bfs::path> vecDirectories;
   auto const aRoot=ToBoostPath(strPath);
   TDataNew<ty> const* pPrevious=nullptr;
   // 2048 elements yield about 188 chunks for 384860 records / 20 cores.
   // Compare neighbouring keys independently; each worker writes to its own
   // boundary flag. File grouping and directory creation stay ordered.
   std::vector<unsigned char> boundaries(vData.size(), 0u);
   oneapi::tbb::parallel_for(
      oneapi::tbb::blocked_range<std::size_t>(1u, vData.size(), 2048u),
      [&](auto const& range) {
         for (std::size_t i = range.begin(); i != range.end(); ++i) {
            auto const& left = vData[i - 1u].first;
            auto const& right = vData[i].first;
            boundaries[i] = static_cast<unsigned char>(
               left.Street() != right.Street()
               || left.District() != right.District()
               || left.UrbanUnit() != right.UrbanUnit()
               || left.City() != right.City());
            }
         });

   aStats.aGroup=clock_ty::now()-aStart;
   aStart=clock_ty::now();
   auto const emitGroup = [&](iterator_ty first, iterator_ty last) {
      auto const& address = first->first;
      if(!pPrevious || pPrevious->City()!=address.City() ||
         pPrevious->UrbanUnit()!=address.UrbanUnit() ||
         pPrevious->District()!=address.District()) {
         oldPath=aRoot/ToBoostPath(fs::path(address.City()))/ToBoostPath(fs::path(address.UrbanUnit()))/ToBoostPath(fs::path(address.District()));
         vecDirectories.push_back(oldPath);
         }
      pPrevious=&address;
      positions.emplace_back(first,last,oldPath/ToBoostPath(fs::path(address.Street()+".csv"s)));
      };

   if (!vData.empty()) {
      std::size_t first = 0u;
      for (std::size_t i = 1u; i < boundaries.size(); ++i) {
         if (boundaries[i] != 0u) {
            emitGroup(vData.cbegin() + static_cast<std::ptrdiff_t>(first),
                      vData.cbegin() + static_cast<std::ptrdiff_t>(i));
            first = i;
            }
         }
      emitGroup(vData.cbegin() + static_cast<std::ptrdiff_t>(first), vData.cend());
      }

   if (positions.empty()) {
      return;
      }

   aStats.aPaths=clock_ty::now()-aStart;
   aStats.uFiles=positions.size();
   aStart=clock_ty::now();
   // Create parent directories once, in parent-before-child order.
   // Shared parents must not race through recursive create_directories.
   std::vector<bfs::path> vecParents;
   FilesystemArena().execute([&] {
   for(auto const& aPath:vecDirectories) vecParents.push_back(aPath.parent_path().parent_path());
   std::ranges::sort(vecParents);
   vecParents.erase(std::unique(vecParents.begin(),vecParents.end()),vecParents.end());
   aStats.uDirectories+=vecParents.size();
   adecc::buildengine::ParallelIndices(vecParents.size(),[&](std::size_t uI) {
      bfs::create_directory(vecParents[uI]);
      });
   vecParents.clear();
   for(auto const& aPath:vecDirectories) vecParents.push_back(aPath.parent_path());
   std::ranges::sort(vecParents);
   vecParents.erase(std::unique(vecParents.begin(),vecParents.end()),vecParents.end());
   aStats.uDirectories+=vecParents.size();
   adecc::buildengine::ParallelIndices(vecParents.size(),[&](std::size_t uI) {
      bfs::create_directory(vecParents[uI]);
      });
   aStats.uDirectories+=vecDirectories.size();
   adecc::buildengine::ParallelIndices(vecDirectories.size(),[&](std::size_t uI) {
      bfs::create_directory(vecDirectories[uI]);
      });
   });
   aStats.aCreate=clock_ty::now()-aStart;
   // Each worker formats and writes the file in the same task. Reuse its
   // buffer and keep timings thread-local; no per-file shared atomics.
   struct Worker {
      boost::iostreams::file_descriptor aDevice;
      std::string strBuffer;
      DirectoryWriteStats::duration_ty aSerialize{},aOpen{},aWrite{},aClose{};
      std::size_t uBytes{};
      };
   oneapi::tbb::enumerable_thread_specific<Worker> aWorkers;
   aStart=clock_ty::now();
   oneapi::tbb::parallel_for(oneapi::tbb::blocked_range<std::size_t>(0,positions.size(),COMPARE_FILE_GRAIN),
      [&](auto const& aRange) {
      auto& aWorker=aWorkers.local();
      auto& strBuffer=aWorker.strBuffer;
      for(std::size_t uI=aRange.begin();uI<aRange.end();++uI) {
      auto const& aGroup=positions[uI];
#if COMPARE_IO_DIAGNOSTICS
      auto aPhase=clock_ty::now();
#endif
      strBuffer.clear();
      strBuffer.reserve(static_cast<std::size_t>(aGroup.last-aGroup.first)*70u);
      for(auto aIt=aGroup.first;aIt!=aGroup.last;++aIt) {
         auto const& [aAddress,aResult]=*aIt;
         strBuffer.append(aAddress.StreetNumber());
         strBuffer.push_back(';');
         strBuffer.append(aAddress.ZipCode());
         strBuffer.push_back(';');
         strBuffer.append(aAddress.UrbanUnitOld());
         strBuffer.push_back(';');
         append_Double_to_String_short(strBuffer,aAddress.Latitude(),9);
         strBuffer.push_back(';');
         append_Double_to_String_short(strBuffer,aAddress.Longitude(),9);
         strBuffer.push_back(';');
         append_Double_to_String_short(strBuffer,aResult.first,3);
         strBuffer.push_back(';');
         append_Double_to_String_short(strBuffer,aResult.second,3);
         strBuffer.append("\r\n");
         }
#if COMPARE_IO_DIAGNOSTICS
      auto aNow=clock_ty::now();
      aWorker.aSerialize+=aNow-aPhase;
      aPhase=aNow;
#endif
      adecc::buildengine::OpenBinarySink(aWorker.aDevice,aGroup.file);
#if COMPARE_IO_DIAGNOSTICS
      aNow=clock_ty::now();
      aWorker.aOpen+=aNow-aPhase;
      aPhase=aNow;
#endif
      adecc::buildengine::WriteExactBytes(aWorker.aDevice,strBuffer);
#if COMPARE_IO_DIAGNOSTICS
      aNow=clock_ty::now();
      aWorker.aWrite+=aNow-aPhase;
      aPhase=aNow;
#endif
      aWorker.aDevice.close();
#if COMPARE_IO_DIAGNOSTICS
      aWorker.aClose+=clock_ty::now()-aPhase;
#endif
      aWorker.uBytes+=strBuffer.size();
      }
      });
   aStats.aOutput=clock_ty::now()-aStart;
   for(auto const& aWorker:aWorkers) {
      aStats.aSerialize+=aWorker.aSerialize;
      aStats.aOpen+=aWorker.aOpen;
      aStats.aWrite+=aWorker.aWrite;
      aStats.aClose+=aWorker.aClose;
      aStats.uBytes+=aWorker.uBytes;
      }
   }

   /// \brief Check exact bytes, file sets, and subdirectory sets.
   inline void RequireSameFile(fs::path const& aLeft,fs::path const& aRight) {
      adecc::FileLineRangeView<true,false> a(aLeft),b(aRight);
      if(a.buffer()!=b.buffer()) throw std::runtime_error("Reference byte mismatch: "+aLeft.string());
      }

   inline void RequireSameTree(fs::path const& aLeft,fs::path const& aRight) {
      auto Collect=[](fs::path const& aRoot) {
         std::vector<std::pair<fs::path,bool>> vec;
         for(auto const& aEntry:fs::recursive_directory_iterator(aRoot)) {
            if(aEntry.is_symlink()) throw std::runtime_error("Unexpected symlink in comparison tree");
            vec.emplace_back(aEntry.path().lexically_relative(aRoot),aEntry.is_directory());
            }
         std::ranges::sort(vec);
         return vec;
         };
      auto const vecLeft=Collect(aLeft);
      auto const vecRight=Collect(aRight);
      if(vecLeft!=vecRight) throw std::runtime_error("Reference tree mismatch: "+aLeft.string());
      for(auto const& [aRelative,bDirectory]:vecLeft)
         if(!bDirectory) RequireSameFile(aLeft/aRelative,aRight/aRelative);
      }

   inline void RequireSameOutput(fs::path const& aRoot,fs::path const& aReference) {
      for(auto const* szName:{"Testausgabe.txt","Testausgabe_alle.txt"})
         RequireSameFile(aRoot/szName,aReference/szName);
      std::vector<fs::path> vecLeft,vecRight;
      for(auto const& aEntry:fs::directory_iterator(aRoot)) if(aEntry.is_directory()) vecLeft.push_back(aEntry.path().filename());
      for(auto const& aEntry:fs::directory_iterator(aReference)) if(aEntry.is_directory()) vecRight.push_back(aEntry.path().filename());
      std::ranges::sort(vecLeft);std::ranges::sort(vecRight);
      if(vecLeft!=vecRight) throw std::runtime_error("Reference root directory mismatch");
      for(auto const& aName:vecLeft) RequireSameTree(aRoot/aName,aReference/aName);
      }
   }
