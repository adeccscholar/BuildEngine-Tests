#pragma once
#include <chrono>
#include <functional>
#include <utility>

namespace aoc {
   /// \brief Measure one invocation without rendering or reporting overhead.
   /// \tparam F Callable returning a result by value.
   /// \param aFunction Callable to measure.
   /// \returns Result and elapsed milliseconds.
   template<class F>
   auto Measure(F&& aFunction) {
      auto const aStart = std::chrono::steady_clock::now();
      auto aResult = std::invoke(std::forward<F>(aFunction));
      auto const aEnd = std::chrono::steady_clock::now();
      return std::pair{std::move(aResult),
         std::chrono::duration<double,std::milli>(aEnd-aStart).count()};
      }
   }
