// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "MyProcess.h"
#include <adecc/cpp_domain/text_blocks.h>
#include <file_range.h>
#include <chrono>
#include <numeric>
#include <iomanip>
#include <limits>
#include <array>

namespace {
   using Clock = std::chrono::steady_clock;
   using Data = data_vector<double>;

   double Milliseconds(Clock::time_point aStart) {
      return std::chrono::duration<double,std::milli>(Clock::now()-aStart).count();
      }

   /// \brief Parse a block directly into its assigned result interval.
   void ParseRecord(TDataNew<double>& aRecord, std::string_view svLine) {
      std::size_t uField=0;
      for(auto const& aField : std::ranges::split_view(svLine,std::string_view{";"})) {
         std::string_view const svField{aField.begin(),aField.end()};
         switch(uField++) {
            case 0: aRecord.City(svField); break;
            case 1: aRecord.Street(svField); break;
            case 2: aRecord.StreetNumber(svField); break;
            case 3: aRecord.ZipCode(svField); break;
            case 4: aRecord.UrbanUnit(svField); break;
            case 5: aRecord.UrbanUnitOld(svField); break;
            case 6: aRecord.District(svField); break;
            case 7: aRecord.Latitude(svField); break;
            case 8: aRecord.Longitude(svField); break;
            default: throw std::runtime_error("Too many fields");
            }
         }
      if(uField!=9) throw std::runtime_error("Missing fields");
      }

   struct Timings {
      double flRead{},flPartition{},flCount{},flAllocate{},flParse{},flTotal{};
      };

   /// \brief Ordered parallel materialization without a per-line index.
   Timings ReadBlocks(Data& vecData, std::filesystem::path const& aPath,
                      std::size_t uBlockBytes) {
      auto const aTotal=Clock::now();
      auto aStart=Clock::now();
      adecc::FileLineRangeView<true,true> aFile(aPath);
      Timings aTimes;
      aTimes.flRead=Milliseconds(aStart);
      aStart=Clock::now();
      auto const vecBlocks=adecc::domain::PartitionLines(aFile.buffer(),uBlockBytes);
      aTimes.flPartition=Milliseconds(aStart);
      aStart=Clock::now();
      std::vector<std::size_t> vecOffsets(vecBlocks.size()+1);
      oneapi::tbb::parallel_for(oneapi::tbb::blocked_range<std::size_t>(0,vecBlocks.size()),
         [&](auto const& aRange) {
            for(std::size_t uI=aRange.begin();uI<aRange.end();++uI)
               vecOffsets[uI+1]=adecc::domain::CountLines(vecBlocks[uI].svText);
            });
      std::partial_sum(vecOffsets.begin(),vecOffsets.end(),vecOffsets.begin());
      aTimes.flCount=Milliseconds(aStart);
      aStart=Clock::now();
      vecData.resize(vecOffsets.back());
      aTimes.flAllocate=Milliseconds(aStart);
      aStart=Clock::now();
      oneapi::tbb::parallel_for(oneapi::tbb::blocked_range<std::size_t>(0,vecBlocks.size()),
         [&](auto const& aRange) {
            for(std::size_t uI=aRange.begin();uI<aRange.end();++uI) {
               std::size_t uRow=vecOffsets[uI];
               // Keep exactly the legacy field byte semantics; the coordinate
               // parser already handles the final CR in a CRLF record.
               adecc::domain::ForEachLine<false>(vecBlocks[uI].svText,
                  [&](std::string_view svLine) {
                     ParseRecord(vecData[uRow++].first,svLine);
                     });
               if(uRow!=vecOffsets[uI+1]) throw std::logic_error("Line count mismatch");
               }
            });
      aTimes.flParse=Milliseconds(aStart);
      aTimes.flTotal=Milliseconds(aTotal);
      return aTimes;
      }

   bool Equal(Data const& aLeft,Data const& aRight) {
      if(aLeft.size()!=aRight.size()) return false;
      for(std::size_t uI=0;uI<aLeft.size();++uI) {
         auto const& a=aLeft[uI].first;
         auto const& b=aRight[uI].first;
         if(a.City()!=b.City() || a.Street()!=b.Street() ||
            a.StreetNumber()!=b.StreetNumber() || a.ZipCode()!=b.ZipCode() ||
            a.UrbanUnit()!=b.UrbanUnit() || a.UrbanUnitOld()!=b.UrbanUnitOld() ||
            a.District()!=b.District() || a.Position()!=b.Position() ||
            a.StreetNumberValue()!=b.StreetNumberValue() ||
            a.StreetNumberSuffix()!=b.StreetNumberSuffix()) return false;
         }
      return true;
      }

   bool VerifyBlocks() {
      using namespace adecc::domain;
      for(std::string_view svText : {"", "a", "a\n", "\n", "\n\n", "a\r\nb\nc", "a\n\nb\n", "abcdef\nz"}) {
         std::vector<std::string_view> vecExpected;
         ForEachLine(svText,[&](std::string_view sv){vecExpected.push_back(sv);});
         for(std::size_t uSize=1;uSize<=8;++uSize) {
            std::vector<std::string_view> vecActual;
            std::size_t uCount=0,uOffset=0;
            for(auto const& aBlock:PartitionLines(svText,uSize)) {
               if(aBlock.uOffset!=uOffset) return false;
               uOffset+=aBlock.svText.size();
               uCount+=CountLines(aBlock.svText);
               ForEachLine(aBlock.svText,[&](std::string_view sv){vecActual.push_back(sv);});
               }
            if(vecActual!=vecExpected || uCount!=vecExpected.size() || uOffset!=svText.size()) return false;
            }
         }
      return CountLines("a\n")==1 && CountLines("a")==1 && CountLines("\n\n")==2;
      }
   }

int main(int iArgc,char** pszArgv) {
   try {
      ConfigureConsoleCodePage();
      if(iArgc==2 && std::string_view{pszArgv[1]}=="--verify") return VerifyBlocks()?0:1;
      if(iArgc!=2) {
         std::cerr<<"Usage: compare-read-blocks <berlin_infos.dat>\n";
         return 2;
         }
      std::filesystem::path const aPath{pszArgv[1]};
      std::size_t uBytes{};
      {
         adecc::FileLineRangeView<true,true> aProbe(aPath);
         if(!aProbe.buffer().empty() && aProbe.buffer().back()!='\n')
            throw std::runtime_error("Legacy comparison requires terminal LF");
         uBytes=aProbe.buffer().size();
         }
      Data vecReference;
      auto const aStart=Clock::now();
      Reading<double>(vecReference,aPath);
      double const flLegacy=Milliseconds(aStart);
      std::cout<<std::fixed<<std::setprecision(3)
         <<"Legacy: "<<flLegacy<<" ms; records="<<vecReference.size()<<"; bytes="<<uBytes<<"\n";
      for(std::size_t uBlock : {64u*1024u,256u*1024u,1024u*1024u}) {
         Data vecCandidate;
         auto const aTimes=ReadBlocks(vecCandidate,aPath,uBlock);
         if(!Equal(vecReference,vecCandidate)) throw std::runtime_error("Record mismatch");
         std::cout<<"Block "<<uBlock<<" bytes: total="<<aTimes.flTotal
            <<" ms; read="<<aTimes.flRead<<"; partition="<<aTimes.flPartition
            <<"; count="<<aTimes.flCount<<"; allocate="<<aTimes.flAllocate
            <<"; parse="<<aTimes.flParse<<"; exact match=PASS\n";
         }
      return 0;
      }
   catch(std::exception const& aError) {
      std::cerr<<aError.what()<<'\n';
      return 1;
      }
   }
