// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// BuildEngine Algorithm Laboratory / adecc Scholar
// Independent showcase; see AoC2026/ATTRIBUTION.md for legal information and credits.

#pragma once
#include <array>
#include <span>
#include <string_view>
#include <string>
#include <algorithm>
#include <SDL.h>

namespace aoc::about {
   struct Library {
      std::string_view svName,svVersion,svAuthor,svLicense,svUrl,svUse;
      };
   inline constexpr Library aCore{"adecc-core-lib","repository revision","adecc Systemhaus GmbH and contributors","PolyForm Noncommercial 1.0.0; alternative adecc Book License (draft)","https://github.com/adeccscholar/adecc-core-lib","Reusable input, containers and domain algorithms."};
   inline constexpr Library aBoost{"Boost.Unordered","1.92.0","Boost community and contributors","BSL-1.0","https://www.boost.org/libs/unordered/","Flat hash maps for frequency aggregation."};
   inline constexpr Library aTbb{"Intel oneTBB","2023.2.0","Intel and contributors / UXL Foundation","Apache-2.0","https://github.com/uxlfoundation/oneTBB","Parallel algorithms and task scheduling."};
   inline constexpr Library aSdl{"SDL2","2.32.10","Sam Lantinga and SDL contributors","Zlib","https://www.libsdl.org/","Window, input and rendering transport."};
   inline constexpr Library aSkia{"Skia","153","Google and contributors","BSD-3-Clause; bundled notices also apply","https://skia.org/","Raster/vector graphics and antialiased fonts."};
   inline constexpr Library aImgui{"Dear ImGui","1.93.0","Omar Cornut and contributors","MIT","https://github.com/ocornut/imgui","Immediate-mode analysis interface."};
   inline constexpr Library aImplot{"ImPlot","1.1","Evan Pezent and contributors","MIT","https://github.com/epezent/implot","Interactive charts."};
   inline constexpr Library aBenchmark{"Google Benchmark","1.10.0","Google and contributors","Apache-2.0","https://github.com/google/benchmark","Independent performance benchmarks."};
   inline constexpr Library aJson{"JSON for Modern C++","3.12.0","Niels Lohmann and contributors","MIT","https://github.com/nlohmann/json","Structured route input."};
   inline constexpr std::array arrDay1{aCore,aBoost,aTbb,aSdl,aImgui,aImplot};
   inline constexpr std::array arrDay1Showcase{aCore,aBoost,aTbb,aSdl,aSkia};
   inline constexpr std::array arrDay2{aCore,aSdl,aSkia,aJson};
   inline constexpr std::array arrDay3{aCore,aSdl,aSkia,aTbb};
   inline constexpr std::string_view svMission="Independent educational and technical showcase of BuildEngine and adecc-core-lib. External puzzle references provide application cases for modern native C++, mathematics, library integration, performance and visualization. Routines from previous years are reused and generalized where appropriate.";
   inline constexpr std::string_view svPolicy="Advent of Code is a registered trademark in the United States. Its original content, design elements, language, styles and concept are protected. This independent project only references and links to individual puzzles and does not reproduce original puzzle text, supplied examples, personal inputs or protected design elements. It is not affiliated with, sponsored by or endorsed by Advent of Code. Independent solution implementations retain their own applicable licenses.";
   inline constexpr std::string_view svNotices="Catalog versions at this revision; direct component credits only. Preserve installed package licenses, bundled and transitive notices and reconcile the SBOM before distribution. Core Book License is a draft; historical MIT grants remain unaffected. Legal source: https://adventofcode.com/2026/about";

   /** \brief Shared modal input and scrolling state. */
   struct Dialog {
      bool bOpen{};
      int iScroll{},iMaxScroll{};
      void Toggle() noexcept {bOpen=!bOpen;iScroll=0;}
      bool Handle(SDL_Event const& aEvent) {
         if(aEvent.type==SDL_KEYDOWN && !aEvent.key.repeat && aEvent.key.keysym.sym==SDLK_F1) {
            Toggle();return true;
            }
         if(!bOpen || aEvent.type==SDL_QUIT || aEvent.type==SDL_WINDOWEVENT) return false;
         if(aEvent.type==SDL_DROPFILE) SDL_free(aEvent.drop.file);
         if(aEvent.type==SDL_MOUSEWHEEL) iScroll-=aEvent.wheel.y*64;
         if(aEvent.type==SDL_KEYDOWN) {
            switch(aEvent.key.keysym.sym) {
               case SDLK_ESCAPE:case SDLK_RETURN:bOpen=false;break;
               case SDLK_UP:iScroll-=40;break;
               case SDLK_DOWN:iScroll+=40;break;
               case SDLK_PAGEUP:iScroll-=330;break;
               case SDLK_PAGEDOWN:iScroll+=330;break;
               case SDLK_HOME:iScroll=0;break;
               case SDLK_END:iScroll=iMaxScroll;break;
               default:break;
               }
            }
         iScroll=std::clamp(iScroll,0,iMaxScroll);
         return true;
         }
      };
   }
