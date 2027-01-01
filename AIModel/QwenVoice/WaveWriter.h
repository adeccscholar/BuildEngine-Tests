#pragma once
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>

namespace adecc::voice {

/** \brief Write a Qwen 24 kHz mono result as signed PCM16 WAV.
\details Uses an atomic temporary artifact and refuses existing outputs.
\param aPath Final WAV location.
\param aSamples Floating-point mono samples at exactly 24000 Hz.
\throw std::exception On invalid samples, oversized media or write failure.
*/
inline void WriteWave(std::filesystem::path const& aPath,
                      std::span<float const> aSamples) {
   if(aSamples.empty() || aSamples.size()>(UINT32_MAX-36u)/2u)
      throw std::runtime_error("Invalid Qwen WAV length");
   if(std::filesystem::exists(aPath))
      throw std::runtime_error("Qwen WAV already exists");
   auto aTemp=aPath; aTemp += ".partial";
   if(std::filesystem::exists(aTemp))
      throw std::runtime_error("Interrupted Qwen WAV exists");
   static_assert(std::endian::native==std::endian::little);
   std::ofstream aOut(aTemp,std::ios::binary);
   if(!aOut) throw std::runtime_error("Cannot open Qwen WAV");
   auto Write=[&](auto aValue){
      aOut.write(reinterpret_cast<char const*>(&aValue),sizeof(aValue));
   };
   auto const uBytes=static_cast<std::uint32_t>(aSamples.size()*2);
   aOut.write("RIFF",4); Write(std::uint32_t{36}+uBytes);
   aOut.write("WAVEfmt ",8); Write(std::uint32_t{16});
   Write(std::uint16_t{1}); Write(std::uint16_t{1});
   Write(std::uint32_t{24000}); Write(std::uint32_t{48000});
   Write(std::uint16_t{2}); Write(std::uint16_t{16});
   aOut.write("data",4); Write(uBytes);
   for(auto const fl:aSamples) {
      if(!std::isfinite(fl)) throw std::runtime_error("Qwen produced a non-finite sample");
      Write(static_cast<std::int16_t>(std::lround(
         std::clamp(fl,-1.0f,1.0f)*32767.0f)));
   }
   aOut.flush();
   aOut.close();
   if(!aOut || std::filesystem::file_size(aTemp)!=44u+uBytes)
      throw std::runtime_error("Qwen WAV write failed");
   std::filesystem::rename(aTemp,aPath);
}
} // namespace adecc::voice
