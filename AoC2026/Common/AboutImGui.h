// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// BuildEngine Algorithm Laboratory / adecc Scholar
// Independent showcase; see AoC2026/ATTRIBUTION.md for legal information and credits.

#pragma once
#include "AboutInfo.h"
#include <imgui.h>

namespace aoc::about {
   /** \brief Render shared annotations in the existing ImGui context. */
   inline void DrawImGui(bool bOpen,std::string_view svTitle,
      std::span<Library const> aLibraries,std::string_view svPuzzle) {
      if(bOpen) ImGui::OpenPopup("BuildEngine showcase information");
      auto const aDisplay=ImGui::GetIO().DisplaySize;
      ImGui::SetNextWindowSize({std::min(780.0F,aDisplay.x*.9F),std::min(650.0F,aDisplay.y*.9F)},ImGuiCond_Appearing);
      if(ImGui::BeginPopupModal("BuildEngine showcase information",nullptr)) {
         ImGui::TextColored({.36F,.91F,.90F,1},"BuildEngine / adecc Scholar");
         ImGui::TextUnformatted(svTitle.data(),svTitle.data()+svTitle.size());
         ImGui::Separator();
         if(ImGui::BeginChild("Annotations",{0,-ImGui::GetFrameHeightWithSpacing()*2},ImGuiChildFlags_Borders)) {
            ImGui::TextWrapped("%s",svMission.data());
            ImGui::TextWrapped("%s",svPolicy.data());
            ImGui::TextUnformatted(svPuzzle.data(),svPuzzle.data()+svPuzzle.size());
            for(auto const& aLib:aLibraries) {
               ImGui::Separator();
               ImGui::TextColored({1,.84F,.54F,1},"%s / %s",aLib.svName.data(),aLib.svVersion.data());
               ImGui::TextWrapped("%s",aLib.svAuthor.data());
               ImGui::TextWrapped("License: %s",aLib.svLicense.data());
               ImGui::TextWrapped("%s",aLib.svUse.data());
               ImGui::TextWrapped("%s",aLib.svUrl.data());
               }
            ImGui::Separator();
            ImGui::TextWrapped("%s",svNotices.data());
            }
         ImGui::EndChild();
         if(ImGui::Button("Close") || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
         ImGui::EndPopup();
         }
      }
   }
