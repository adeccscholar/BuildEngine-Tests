#pragma once
#include "MesaRuntime.h"
#include <imgui.h>
namespace adecc::graphics {
/**
\brief Stateful, shared Dear ImGui backend controls.
\details Selection is applied by a new process, never by replacing the active
   OpenGL function table or modifying an existing SDL/WGL context. The current
   managed Mesa package enables softpipe and d3d12 only. Zink remains visible
   as an unavailable future option and cannot be launched.
*/
class MesaBackendControls final {
   tensor_nebula::MesaDriver const theActiveDriver;
   tensor_nebula::PreferredAdapter const theActiveAdapter;
   int iRequestedDriver;
   int iRequestedAdapter;
public:
   /**
   \brief Initializes UI choices from the active backend request.
   \details Preserves selections until the user explicitly applies them.
   \param theDriver Current Gallium driver.
   \param theAdapter Current D3D12 adapter preference.
   \throw Nothing intentionally.
   */
   MesaBackendControls(tensor_nebula::MesaDriver const theDriver,
      tensor_nebula::PreferredAdapter const theAdapter) noexcept :
      theActiveDriver(theDriver),theActiveAdapter(theAdapter),
      iRequestedDriver(static_cast<int>(theDriver)),
      iRequestedAdapter(static_cast<int>(theAdapter)) {}

   /**
   \brief Displays the common driver and adapter selectors.
   \details The Apply button only starts a new process when the selection
      differs from the active request. A successful launch is reported to the
      caller so it can exit its current frame loop after EndFrame.
   \param svRenderer Actual GL_RENDERER evidence.
   \returns True when a replacement process has started.
   \throw std::runtime_error If CreateProcessW fails.
   */
   [[nodiscard]] bool Draw(std::string_view const svRenderer) {
      ImGui::SeparatorText("GRAPHICS BACKEND");
      static constexpr std::array<char const*,3> arrChoices {
         "Softpipe / CPU reference",
         "D3D12 / GPU (Mesa)",
         "Zink / Vulkan (not built)"
      };
      ImGui::Combo("OpenGL backend",&iRequestedDriver,
         arrChoices.data(),static_cast<int>(arrChoices.size()));
      if(iRequestedDriver==static_cast<int>(tensor_nebula::MesaDriver::zink)) {
         ImGui::TextDisabled(
            "Zink unavailable: managed Mesa 26.2.1 was built without Zink.");
      }
      static constexpr std::array<char const*,3> arrAdapters {
         "Automatic", "Intel", "NVIDIA"
      };
      if(iRequestedDriver==static_cast<int>(tensor_nebula::MesaDriver::d3d12)) {
         ImGui::Combo("D3D12 adapter",&iRequestedAdapter,
            arrAdapters.data(),static_cast<int>(arrAdapters.size()));
      }
      ImGui::TextWrapped("Actual renderer: %.*s",
         static_cast<int>(svRenderer.size()),svRenderer.data());
      bool const bChanged=iRequestedDriver!=static_cast<int>(theActiveDriver) ||
         iRequestedAdapter!=static_cast<int>(theActiveAdapter);
      if(bChanged) {
         ImGui::TextDisabled("Switching backend requires a new process.");
         if(iRequestedDriver==static_cast<int>(tensor_nebula::MesaDriver::zink)) {
            ImGui::BeginDisabled();
            ImGui::Button("Apply backend and restart");
            ImGui::EndDisabled();
         }
         else if(ImGui::Button("Apply backend and restart"))
            return LaunchMesaSelection(
               static_cast<tensor_nebula::MesaDriver>(iRequestedDriver),
               static_cast<tensor_nebula::PreferredAdapter>(iRequestedAdapter));
      }
      return false;
   }
};

} // namespace adecc::graphics
