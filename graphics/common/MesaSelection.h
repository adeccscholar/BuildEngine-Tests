#pragma once

#include "../tensor-nebula/MesaBackend.h"

#include <cstddef>
#include <initializer_list>
#include <stdexcept>
#include <string_view>

namespace adecc::graphics {

/**
\brief Selection parsed from a WinMain command line.
\details The process command line has no effect until applied before SDL/WGL.
*/
struct MesaSelection final {
   tensor_nebula::MesaDriver theDriver {tensor_nebula::MesaDriver::d3d12};
   tensor_nebula::PreferredAdapter theAdapter {
      tensor_nebula::PreferredAdapter::automatic};
};

/**
\brief Reads the explicit Mesa driver and adapter switches from WinMain.
\details Only exact supported tokens are accepted; unknown existing showcase
   arguments are ignored so file paths and unrelated options remain intact.
\param pszArguments Raw WinMain argument string, without executable path.
\returns Requested Mesa selection.
\throw std::invalid_argument On an unsupported explicit Mesa value.
*/
[[nodiscard]] inline MesaSelection ParseMesaSelection(
   char const* const pszArguments) {
   MesaSelection aSelection {};
   std::string_view const svArguments=pszArguments?pszArguments:"";
   for(std::string_view const svPrefix : {
      std::string_view{"--mesa-backend="},
      std::string_view{"--mesa-adapter="}}) {
      std::size_t const uStart=svArguments.find(svPrefix);
      if(uStart==std::string_view::npos)
         continue;
      std::size_t const uValue=uStart+svPrefix.size();
      std::size_t const uEnd=svArguments.find_first_of(" \t\r\n\"",uValue);
      std::string_view const svValue=svArguments.substr(uValue,uEnd-uValue);
      if(svPrefix=="--mesa-backend=")
         aSelection.theDriver=tensor_nebula::ParseMesaBackend(svValue);
      else
         aSelection.theAdapter=tensor_nebula::ParseMesaAdapter(svValue);
   }
   if(aSelection.theDriver==tensor_nebula::MesaDriver::zink)
      aSelection.theAdapter=tensor_nebula::PreferredAdapter::automatic;
   return aSelection;
}

} // namespace adecc::graphics
