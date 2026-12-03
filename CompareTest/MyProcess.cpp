// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0

#include "MyProcess.h"
#include "MyCheck.h"
#if defined(COMPARE_USE_BLOCK_READER)
#include "ReadBlocks.h"
#include "FastIo.h"
#endif


void Rechentest(fs::path const& directory, int iCount) {
   using myTimeType = std::chrono::microseconds;  // std::chrono::milliseconds
   static const double time_factor = 1000000.;    // 1000.
   static const int    time_prec = 6;           // 3

   data_vector<double> vData;
#if defined(COMPARE_USE_BLOCK_READER)
   compare_fast::DirectoryWriteStats aDirectoryStats;
#endif
   data_vector<double>::iterator it;
   Location<double> point = { 52.520803, 13.40945 };
   static const std::string strFilename = "berlin_infos.dat";
   static const std::string strOutput_all = "Testausgabe_alle.txt";
   static const std::string strOutput = "Testausgabe.txt";

   fs::path    filename = directory / strFilename;
   fs::path    output_all = directory / strOutput_all;
   fs::path    output = directory / strOutput;

   std::vector<std::string> captions;

   using call_func = std::function<void()>;
   using mySizeRet = std::optional<size_t>;
   using size_func = std::function<mySizeRet()>;

   size_func addresses_size = [&vData]() -> mySizeRet {
      return std::make_optional<size_t>(vData.size());
   };

   size_func addresses_capacity = [&vData]() -> mySizeRet {
      return std::make_optional<size_t>(vData.capacity());
   };

   size_func value_size = [&it, &vData]() -> mySizeRet {
      return std::make_optional<size_t>(std::distance(vData.begin(), it));
   };

   size_func empty_size = []() -> mySizeRet { std::optional<size_t> ret{ }; return ret; };

   std::vector<std::tuple<std::string, std::string, std::string, call_func, size_func>> test_funcs = {
      { "delete file"s, "delete all output file "s, "output files deleted"s,
            [&directory]() {
               for (fs::path dir{ directory }; auto const& file : { "testausgabe.txt", "testausgabe_alle.txt" }) {
                  fs::remove(dir / file);
                  }
               },
         empty_size },
      { "read file"s, "read file \""s + strFilename + "\""s, "datasets read from file"s,
#if defined(COMPARE_USE_BLOCK_READER)
            [&vData, &filename]() {
               compare_blocks::ReadBlocks(vData, filename, COMPARE_BLOCK_BYTES);
               },
#else
            std::bind(Reading<double>, std::ref(vData), std::cref(filename)),
#endif
            addresses_size
      },
                  // -----------------------------------------------------------------------------
                  { "calc point"s, "calculate data"s, "datasets calculated for point"s,
                        [&vData, &point]() { CalculateRange(point, vData.begin(), vData.end()); },
                  //std::bind(CalculateRange<double>, std::cref(point), vData.begin(), vData.end()),
                  addresses_size
            },
                  // -----------------------------------------------------------------------------
                  { "sort din"s, "sort data"s, "datasets sorted in vector"s,
                        std::bind(Sorting<double>, std::ref(vData)),
                        addresses_size
                  },
                  // -----------------------------------------------------------------------------
                  { "write all"s, "write data to \""s + strOutput_all + "\""s, "datasets wrote to file"s,
#if defined(COMPARE_USE_BLOCK_READER)
                        [&] { compare_fast::WriteReport<false>(vData.cbegin(),vData.cend(),output_all); },
#else
                        std::bind(Writing<double>, std::cref(vData), std::cref(output_all)),
#endif
                        addresses_size
                  // -----------------------------------------------------------------------------
                  },
                  { "delete dir"s, "delete directory "s, "directories deleted"s,
#if defined(COMPARE_USE_BLOCK_READER)
                        [&] { compare_fast::DeleteDirectoryFast(directory); },
#else
                        std::bind(DeleteDirectories, std::cref(directory)),
#endif
                        empty_size
                  },
                  // -----------------------------------------------------------------------------
                  { "write dir"s, "write data to directory "s, "datasets wrote to directories"s,
#if defined(COMPARE_USE_BLOCK_READER)
                        [&] { compare_fast::WriteDirectoryFast(directory,vData,aDirectoryStats); },
#else
                        std::bind(WriteToDirectory<double>, std::cref(directory), std::ref(vData)),
#endif
                        addresses_size
                  },
                  // -----------------------------------------------------------------------------
                  { "del data"s, "delete data "s, "datasets still in alive"s,
                        [&vData]() {
                            vData.clear();
                            vData.shrink_to_fit();
                            },
                        addresses_capacity
                  },
                  // -----------------------------------------------------------------------------
                  { "read dir"s, "read data from directory "s, "datasets read from directories"s,
#if defined(COMPARE_USE_BLOCK_READER)
                        [&] { compare_fast::ReadDirectoryFast(directory,vData); },
#else
                        std::bind(ReadFromDirectory<double>, std::cref(directory), std::ref(vData)),
#endif
                        addresses_size
                  },
                               // -----------------------------------------------------------------------------
                               { "split data"s, "partitioning data to "s, "datasets partitioned in vector"s,
                                     [&vData, &it]() {
                                        it = std::partition( vData.begin(), vData.end(),
                                                  [](auto const& val) { return val.second.first < 1000.0; });
                                        },
                                     value_size
                               },
                               // -----------------------------------------------------------------------------
                               { "sort part"s, "sort partitioned data "s, "partitioned datasets sorted"s,
                                     [&vData, &it]() {
                                         oneapi::tbb::parallel_sort( vData.begin(), it, [](auto const& lhs, auto const& rhs) {
                                            if (auto cmp = lhs.second.first <=> rhs.second.first; cmp != 0) [[likely]] return cmp > 0;
                                            else if (auto cmp = lhs.second.second <=> rhs.second.second; cmp != 0) return cmp < 0;
                                            else if (auto cmp = lhs.first.Street() <=> rhs.first.Street(); cmp != 0) return cmp < 0;
                                            else return lhs.first.StreetNumber() < rhs.first.StreetNumber();
                                            });
                                         },
                                     value_size
                               },
                                           // -----------------------------------------------------------------------------
                                           { "write part"s, "write this data to \""s + strOutput + "\""s, "datasets wrote to file"s,
                                                 [&vData, &it, &output]() {
#if defined(COMPARE_USE_BLOCK_READER)
                                                     compare_fast::WriteReport<true>(vData.begin(),it,output);
#else
                                                     WritingPart<double>(vData.begin(), it, output);
#endif
                                                     },
                                                 value_size
                                                 }
   };

   TTestData<double> test;
#if defined(COMPARE_USE_BLOCK_READER)
   test.strTest = std::format("comparisons test (Boost filesystem + tuned descriptor I/O, {} byte blocks, grain {}, diagnostics {})", COMPARE_BLOCK_BYTES, COMPARE_FILE_GRAIN, COMPARE_IO_DIAGNOSTICS ? "on" : "off");
#else
   test.strTest = "comparisons test"s;
#endif
   test.strDescription = "read and write cadastre data with geographic coordinates and geodetic calculations"s;
   for (int i = 0; auto const& test_func : test_funcs) {
      test.captions_short.emplace_back(std::get<0>(test_func));
      test.captions.emplace_back(std::get<1>(test_func));
   }
   test.captions_short.emplace_back("total"s);

   test.loc = std::locale("de_DE");
   test.strDirectory = directory;
   test.iTestCases = iCount;
   test.prec = time_prec;
   test.start_time = std::chrono::system_clock::now();
   std::string strTimeStamp = get_current_timestamp(test.start_time);
#if defined(COMPARE_USE_BLOCK_READER)
   auto const strPrefix = std::format("boosttuned_{}_g{}_d{}_", COMPARE_BLOCK_BYTES,COMPARE_FILE_GRAIN,COMPARE_IO_DIAGNOSTICS);
#else
   auto const strPrefix = ""s;
#endif
   test.strProtocol = directory / ("protokoll"s + strPrefix + strTimeStamp + ".csv"s);
   test.strOverview = directory / ("overview"s + strPrefix + strTimeStamp + ".txt"s);


   WriteStart<double>(std::cout, test);
   std::cout << std::endl;


   try {
      std::cout << std::format("Check Input with {} ... ", "E:\\Test_Reference");
      auto func_start = myClock::now();
#if defined(COMPARE_USE_BLOCK_READER)
      for(auto const* szName : {"berlin_infos.dat","berlin_spots.txt"})
         compare_fast::RequireSameFile(directory / szName,fs::path("E:\\Test_Reference") / szName);
#else
      Compare_Input(directory, "E:\\Test_Reference");
#endif
      auto func_ende = myClock::now();
      auto runtime = std::chrono::duration_cast<myTimeType>(func_ende - func_start);
      std::cout << std::format(" Done in {:.{}f} sec\n\n", runtime.count() / time_factor, time_prec);
      }
   catch (std::exception& ex) {
      std::cout << std::format("Error while checking input files: {}\n", ex.what());
#if defined(COMPARE_USE_BLOCK_READER)
      throw;
#else
      return;
#endif
      }


   for (int step : std::ranges::iota_view{ 0, test.iTestCases }) {
      std::cout << std::format("{2:} start run {0:} of {1:}\n", step + 1, iCount, get_current_time_and_date());
      //std::cout << get_current_time_and_date() << " start run " << step + 1 << " of " << iCount << std::endl;
      auto time_for_all = myTimeType::zero();
      std::vector<double> measurement;
      for (auto const& test_func : test_funcs) {
         std::cout << std::format("{} {:<45s}-", get_current_time_and_date(), std::get<1>(test_func));
         try {
            auto func_start = myClock::now();
            std::get<3>(test_func)();
            auto func_ende = myClock::now();
            auto runtime = std::chrono::duration_cast<myTimeType>(func_ende - func_start);
            measurement.emplace_back(runtime.count() / time_factor);
            time_for_all += runtime;

            if (auto val = std::get<4>(test_func)(); val) std::cout << std::format("{:>9} ", *val);
            else  std::cout << "          ";

            std::cout << std::format("{:<30} in {:9.{}f} sec\n", std::get<2>(test_func), runtime.count() / time_factor, time_prec);
#if defined(COMPARE_USE_BLOCK_READER)
            if(std::get<0>(test_func)=="write dir") {
               using compare_fast::Milliseconds;
               auto const& a=aDirectoryStats;
               std::cout << std::format(
                  "   [directory I/O] files={}, directory creation requests={}, bytes={}\n"
                  "   wall ms: sort={:.3f}, group={:.3f}, paths={:.3f}, create={:.3f}, output={:.3f}\n"
                  ,
                  a.uFiles,a.uDirectories,a.uBytes,
                  Milliseconds(a.aSort),Milliseconds(a.aGroup),Milliseconds(a.aPaths),
                  Milliseconds(a.aCreate),Milliseconds(a.aOutput));
#if COMPARE_IO_DIAGNOSTICS
               std::cout << std::format("   summed worker ms: serialize={:.3f}, open={:.3f}, write={:.3f}, close={:.3f}\n",
                  Milliseconds(a.aSerialize),Milliseconds(a.aOpen),Milliseconds(a.aWrite),Milliseconds(a.aClose));
#else
               std::cout << "   per-file worker timings disabled\n";
#endif
               }
#endif
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
         }
         catch (std::exception& ex) {
            std::cout << "error: " << ex.what() << "\n";
#if defined(COMPARE_USE_BLOCK_READER)
            throw;
#endif
         }
      }
      measurement.emplace_back(time_for_all.count() / time_factor);
      test.measurements.emplace_back(measurement);
      std::cout << std::endl << get_current_time_and_date() << " " << std::left << "time for all operations "
         << std::right << std::setw(9) << std::setprecision(time_prec) << time_for_all.count() / time_factor << " sec\n";
      std::cout << "\n"s;
      std::cout << std::format("Check with directory {} ...", "E:\\Test_Reference");

      try {
         auto func_start = myClock::now();
#if defined(COMPARE_USE_BLOCK_READER)
         compare_fast::RequireSameOutput(directory,"E:\\Test_Reference");
#else
         Compare_Output(directory, "E:\\Test_Reference");
#endif
         auto func_ende = myClock::now();
         auto runtime = std::chrono::duration_cast<myTimeType>(func_ende - func_start);
         std::cout << std::format(" Done in {:.{}f} sec\n\n", runtime.count() / time_factor, time_prec);
         }
      catch (std::exception& ex) {
         std::cout << std::format("Error while checking input files: {}\n", ex.what());
#if defined(COMPARE_USE_BLOCK_READER)
         throw;
#else
         return;
#endif
         }

      if (step + 1 < test.iTestCases) {
         static const std::string strWait = "clear all data and wait ... | "s;
         auto Clear = []() {
            for (int s = 0; s < strWait.size(); ++s) {
               std::cout << "\b \b";
               std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
         };
         std::cout << strWait;
         vData.clear();
         vData.shrink_to_fit();

         for (auto i : std::views::iota(0, 20)) {
            static char wheel[] = { '/',  '-', '\\',  '|' };
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            std::cout << "\b\b" << wheel[i % 4] << ' ';
         }
         Clear();
      }
   }
   test.end_time = std::chrono::system_clock::now();

   std::ofstream p(test.strProtocol);
   p.imbue(test.loc);
   WriteProtocol<double>(p, test);

   // Auswertung
   p.close();
   p.open(test.strOverview);
   p.imbue(test.loc);
   p.setf(std::ios::fixed);
   p.setf(std::ios::showpoint);
   WriteStatistic<double>(std::cout, test);
   WriteStatistic<double>(p, test);
   std::cout << "\n\nFinished. Good Bye!\n";
}

