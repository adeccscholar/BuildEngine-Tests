#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace adecc::graphics {

/**
\brief Maintains a constant-time rolling arithmetic mean of measured GPU passes.
\details Exactly the latest 64 finite positive completed operations contribute
   to the average. The ring and sum are reset on context or backend changes.
*/
class GpuRollingAverage final {
   static constexpr std::size_t uWindowSize=64;
   std::array<double,uWindowSize> arrTimes {};
   std::size_t uCount {};
   std::size_t uNext {};
   double flSum {};
public:
   /**
   \brief Records one completed measured operation.
   \details Invalid or non-positive measurements are excluded.
   \param flMilliseconds Elapsed GPU time in milliseconds.
   \returns Nothing.
   \throw Nothing.
   */
   void Add(double const flMilliseconds) noexcept {
      if(!(std::isfinite(flMilliseconds) && flMilliseconds>0.0))
         return;
      if(uCount==arrTimes.size())
         flSum-=arrTimes[uNext];
      else
         ++uCount;
      arrTimes[uNext]=flMilliseconds;
      flSum+=flMilliseconds;
      uNext=(uNext+1)%arrTimes.size();
   }

   /**
   \brief Clears all measurements when a new rendering context is selected.
   \details No old GPU backend measurement may contribute to the new mean.
   \returns Nothing.
   \throw Nothing.
   */
   void Reset() noexcept {
      arrTimes.fill(0.0);
      uCount=0;
      uNext=0;
      flSum=0.0;
   }

   /**
   \brief Returns the mean of the most recent valid completed operations.
   \returns Zero if no samples have completed.
   \throw Nothing.
   */
   [[nodiscard]] double MeanMilliseconds() const noexcept {
      return uCount?flSum/static_cast<double>(uCount):0.0;
   }

   /**
   \brief Returns the number of values represented in the mean.
   \returns A value between zero and 64.
   \throw Nothing.
   */
   [[nodiscard]] std::size_t Count() const noexcept { return uCount; }
};

} // namespace adecc::graphics
