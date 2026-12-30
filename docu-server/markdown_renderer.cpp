// SPDX-FileCopyrightText: 2021 - 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0

#include "markdown_renderer.h"

#include <cmark-gfm.h>
#include <cmark-gfm-extension_api.h>
#include <cmark-gfm-core-extensions.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace buildengine_tests::docu {
namespace {

struct MarkdownHeading {
   std::size_t uLevel{};
   std::string strTitle;
   std::string strAnchor;
   };


struct TocPreparation {
   bool boEnabled{};
   std::string strMarkdown;
   std::string strTitle;
   std::string strToken;
   std::string strTocAnchor;
   std::size_t uMainLevel{};
   std::vector<MarkdownHeading> vecHeadings;
   };


[[nodiscard]] std::string ReadMarkdown(
   std::filesystem::path const& aFile
) {
   std::ifstream isFile{ aFile, std::ios::binary };

   if(!isFile) {
      throw std::runtime_error{
         "Markdown file could not be opened: " + aFile.string()
         };
      }

   return std::string{
      std::istreambuf_iterator<char>{ isFile },
      std::istreambuf_iterator<char>{}
      };
   }


[[nodiscard]] std::string_view TrimHorizontalWhitespace(
   std::string_view svValue
) noexcept {
   while(!svValue.empty() &&
         (svValue.front() == ' ' || svValue.front() == '\t')) {
      svValue.remove_prefix(1U);
      }

   while(!svValue.empty() &&
         (svValue.back() == ' ' || svValue.back() == '\t')) {
      svValue.remove_suffix(1U);
      }

   return svValue;
   }


[[nodiscard]] std::string HtmlEscape(
   std::string_view const svValue
) {
   std::string strResult;
   strResult.reserve(svValue.size());

   for(char const chValue : svValue) {
      switch(chValue) {
         case '&': strResult += "&amp;"; break;
         case '<': strResult += "&lt;"; break;
         case '>': strResult += "&gt;"; break;
         case '"': strResult += "&quot;"; break;
         case '\'': strResult += "&#39;"; break;
         default: strResult += chValue; break;
         }
      }

   return strResult;
   }


[[nodiscard]] std::uint64_t MarkdownHash(
   std::string_view const svMarkdown
) noexcept {
   std::uint64_t uHash{ 14695981039346656037ULL };

   for(unsigned char const chValue : svMarkdown) {
      uHash ^= static_cast<std::uint64_t>(chValue);
      uHash *= 1099511628211ULL;
      }

   return uHash;
   }


[[nodiscard]] std::string PlainHeadingTitle(
   std::string_view const svTitle
) {
   std::string strResult;
   strResult.reserve(svTitle.size());

   for(char const chValue : svTitle) {
      if(chValue == '`' ||
         chValue == '*' ||
         chValue == '_') {
         continue;
         }

      strResult += chValue;
      }

   return strResult;
   }


[[nodiscard]] bool ParseTocDirective(
   std::string_view const svLine,
   std::string& strTitle
) {
   std::string_view const svTrimmed =
      TrimHorizontalWhitespace(svLine);

   if(!svTrimmed.starts_with("[TOC|") ||
      !svTrimmed.ends_with(']')) {
      return false;
      }

   std::string_view const svTitle =
      TrimHorizontalWhitespace(
         svTrimmed.substr(
            5U,
            svTrimmed.size() - 6U
            )
         );

   strTitle =
      svTitle.empty()
         ? "Content"
         : std::string{ svTitle };

   return true;
   }


[[nodiscard]] bool ParseHeading(
   std::string_view const svLine,
   std::size_t& uLevel,
   std::string& strTitle
) {
   std::string_view svValue =
      TrimHorizontalWhitespace(svLine);

   uLevel = 0U;

   while(uLevel < svValue.size() &&
         uLevel < 6U &&
         svValue[uLevel] == '#') {
      ++uLevel;
      }

   if(uLevel == 0U ||
      (
         uLevel < svValue.size() &&
         svValue[uLevel] != ' ' &&
         svValue[uLevel] != '\t'
      )) {
      return false;
      }

   svValue.remove_prefix(uLevel);
   svValue = TrimHorizontalWhitespace(svValue);

   std::size_t uHashBegin = svValue.size();

   while(uHashBegin > 0U &&
         svValue[uHashBegin - 1U] == '#') {
      --uHashBegin;
      }

   if(uHashBegin < svValue.size() &&
      uHashBegin > 0U &&
      (
         svValue[uHashBegin - 1U] == ' ' ||
         svValue[uHashBegin - 1U] == '\t'
      )) {
      svValue =
         TrimHorizontalWhitespace(
            svValue.substr(0U, uHashBegin - 1U)
            );
      }

   strTitle = PlainHeadingTitle(svValue);
   return true;
   }


[[nodiscard]] std::size_t FenceLength(
   std::string_view const svLine,
   char const chFence
) noexcept {
   std::size_t uLength{};

   while(uLength < svLine.size() &&
         svLine[uLength] == chFence) {
      ++uLength;
      }

   return uLength;
   }


[[nodiscard]] TocPreparation PrepareToc(
   std::string_view const svMarkdown
) {
   TocPreparation aResult;
   aResult.strMarkdown.reserve(
      svMarkdown.size() + 64U
      );

   std::uint64_t const uDocumentHash =
      MarkdownHash(svMarkdown);
   std::string const strHash =
      std::format("{:016x}", uDocumentHash);

   aResult.strToken =
      "DECKKERNEL_TOC_" + strHash;
   aResult.strTocAnchor =
      "dk-toc-" + strHash;

   bool boAfterToc{};
   bool boInFence{};
   char chFence{};
   std::size_t uFenceLength{};
   std::size_t uPosition{};

   while(uPosition < svMarkdown.size()) {
      std::size_t const uLineEnd =
         svMarkdown.find('\n', uPosition);
      std::size_t const uNext =
         uLineEnd == std::string_view::npos
            ? svMarkdown.size()
            : uLineEnd + 1U;
      std::size_t uContentEnd =
         uLineEnd == std::string_view::npos
            ? svMarkdown.size()
            : uLineEnd;

      if(uContentEnd > uPosition &&
         svMarkdown[uContentEnd - 1U] == '\r') {
         --uContentEnd;
         }

      std::string_view const svLine =
         svMarkdown.substr(
            uPosition,
            uContentEnd - uPosition
            );
      std::string_view const svTrimmed =
         TrimHorizontalWhitespace(svLine);

      bool boFenceLine{};

      if(!svTrimmed.empty() &&
         (
            svTrimmed.front() == '`' ||
            svTrimmed.front() == '~'
         )) {
         char const chCandidate =
            svTrimmed.front();
         std::size_t const uCandidateLength =
            FenceLength(
               svTrimmed,
               chCandidate
               );

         if(uCandidateLength >= 3U) {
            if(!boInFence) {
               boInFence = true;
               chFence = chCandidate;
               uFenceLength = uCandidateLength;
               boFenceLine = true;
               }
            else if(
               chCandidate == chFence &&
               uCandidateLength >= uFenceLength &&
               TrimHorizontalWhitespace(
                  svTrimmed.substr(uCandidateLength)
                  ).empty()
            ) {
               boInFence = false;
               chFence = 0;
               uFenceLength = 0U;
               boFenceLine = true;
               }
            }
         }

      if(!boFenceLine &&
         !boInFence) {
         std::string strDirectiveTitle;

         if(!aResult.boEnabled &&
            ParseTocDirective(
               svLine,
               strDirectiveTitle
               )) {
            aResult.boEnabled = true;
            boAfterToc = true;
            aResult.strTitle =
               std::move(strDirectiveTitle);
            aResult.strMarkdown +=
               aResult.strToken;

            if(uLineEnd != std::string_view::npos) {
               aResult.strMarkdown += '\n';
               }

            uPosition = uNext;
            continue;
            }

         if(boAfterToc) {
            std::size_t uLevel{};
            std::string strTitle;

            if(ParseHeading(
               svLine,
               uLevel,
               strTitle
               )) {
               if(aResult.uMainLevel == 0U ||
                  uLevel < aResult.uMainLevel) {
                  aResult.uMainLevel = uLevel;
                  }

               aResult.vecHeadings.emplace_back(
                  MarkdownHeading{
                     .uLevel = uLevel,
                     .strTitle = std::move(strTitle),
                     .strAnchor =
                        "dk-heading-" +
                        strHash +
                        "-" +
                        std::to_string(
                           aResult.vecHeadings.size() + 1U
                           )
                     }
                  );
               }
            }
         }

      aResult.strMarkdown.append(
         svMarkdown.substr(
            uPosition,
            uNext - uPosition
            )
         );
      uPosition = uNext;
      }

   if(!aResult.boEnabled) {
      aResult.strMarkdown.assign(svMarkdown);
      }

   return aResult;
   }


void AppendTocLevel(
   std::string& strHtml,
   std::vector<MarkdownHeading> const& vecHeadings,
   std::vector<std::size_t> const& vecParents,
   std::size_t const uParent
) {
   bool boOpened{};

   for(std::size_t uHeading{};
       uHeading < vecHeadings.size();
       ++uHeading) {
      if(vecParents[uHeading] != uParent) {
         continue;
         }

      if(!boOpened) {
         strHtml += "<ul>";
         boOpened = true;
         }

      MarkdownHeading const& aHeading =
         vecHeadings[uHeading];

      strHtml +=
         "<li><a href=\"#" +
         aHeading.strAnchor +
         "\">" +
         HtmlEscape(aHeading.strTitle) +
         "</a>";

      AppendTocLevel(
         strHtml,
         vecHeadings,
         vecParents,
         uHeading
         );

      strHtml += "</li>";
      }

   if(boOpened) {
      strHtml += "</ul>";
      }
   }


[[nodiscard]] std::string BuildTocHtml(
   TocPreparation const& aPreparation
) {
   constexpr std::size_t uNoParent =
      static_cast<std::size_t>(-1);

   std::vector<std::size_t> vecParents(
      aPreparation.vecHeadings.size(),
      uNoParent
      );

   for(std::size_t uHeading{};
       uHeading < aPreparation.vecHeadings.size();
       ++uHeading) {
      for(std::size_t uCandidate = uHeading;
          uCandidate > 0U;
          --uCandidate) {
         std::size_t const uPrevious =
            uCandidate - 1U;

         if(
            aPreparation.vecHeadings[uPrevious].uLevel <
            aPreparation.vecHeadings[uHeading].uLevel
         ) {
            vecParents[uHeading] = uPrevious;
            break;
            }
         }
      }

   std::string strHtml =
      "<a id=\"" +
      aPreparation.strTocAnchor +
      "\"></a>\n"
      "<nav class=\"markdown-toc\" aria-label=\"" +
      HtmlEscape(aPreparation.strTitle) +
      "\"><h2>" +
      HtmlEscape(aPreparation.strTitle) +
      "</h2>";

   AppendTocLevel(
      strHtml,
      aPreparation.vecHeadings,
      vecParents,
      uNoParent
      );

   strHtml += "</nav>\n";
   return strHtml;
   }


void ApplyTocHtml(
   std::string& strHtml,
   TocPreparation const& aPreparation
) {
   if(!aPreparation.boEnabled) {
      return;
      }

   std::string const strPlaceholder =
      "<p>" +
      aPreparation.strToken +
      "</p>";

   std::size_t const uPlaceholder =
      strHtml.find(strPlaceholder);

   if(uPlaceholder == std::string::npos) {
      throw std::runtime_error{
         "Markdown TOC placeholder was not rendered as expected"
         };
      }

   std::string const strToc =
      BuildTocHtml(aPreparation);

   strHtml.replace(
      uPlaceholder,
      strPlaceholder.size(),
      strToc
      );

   std::size_t uSearch =
      uPlaceholder + strToc.size();

   for(MarkdownHeading const& aHeading :
       aPreparation.vecHeadings) {
      std::string const strHeadingTag =
         "<h" +
         std::to_string(aHeading.uLevel) +
         ">";

      std::size_t uHeading =
         strHtml.find(
            strHeadingTag,
            uSearch
            );

      if(uHeading == std::string::npos) {
         throw std::runtime_error{
            "Markdown TOC heading sequence does not match rendered HTML"
            };
         }

      std::string strPrefix;

      if(aHeading.uLevel ==
         aPreparation.uMainLevel) {
         strPrefix +=
            "<p class=\"markdown-back-to-toc\">"
            "<a href=\"#" +
            aPreparation.strTocAnchor +
            "\">Back to " +
            HtmlEscape(aPreparation.strTitle) +
            "</a></p>\n";
         }

      if(!strPrefix.empty()) {
         strHtml.insert(
            uHeading,
            strPrefix
            );
         uHeading += strPrefix.size();
         }

      std::string const strAnchoredHeadingTag =
         "<h" +
         std::to_string(aHeading.uLevel) +
         " id=\"" +
         aHeading.strAnchor +
         "\">";

      strHtml.replace(
         uHeading,
         strHeadingTag.size(),
         strAnchoredHeadingTag
         );

      uSearch =
         uHeading +
         strAnchoredHeadingTag.size();
      }
   }


[[nodiscard]] bool ContainsMath(
   std::string_view const svMarkdown
) noexcept {
   return svMarkdown.find("$$") != std::string_view::npos ||
          svMarkdown.find("\\(") != std::string_view::npos ||
          svMarkdown.find("\\[") != std::string_view::npos;
   }


[[nodiscard]] MarkdownRenderResult RenderMarkdown(
   std::filesystem::path const& aRuntimeDirectory,
   std::string_view const svMarkdown
) {
   TocPreparation const aToc =
      PrepareToc(svMarkdown);
   std::string_view const svPreparedMarkdown{
      aToc.strMarkdown
      };

   (void)aRuntimeDirectory;
   cmark_mem* const pMemory = cmark_get_default_mem_allocator();
   if(pMemory == nullptr || pMemory->free == nullptr) {
      throw std::runtime_error{ "cmark-gfm allocator is unavailable" };
      }

   cmark_gfm_core_extensions_ensure_registered();

   struct ParserDeleter {
      decltype(&cmark_parser_free) fnFree{};

      void operator()(cmark_parser* pParser) const noexcept {
         if(pParser != nullptr && fnFree != nullptr) {
            fnFree(pParser);
            }
         }
      };

   struct NodeDeleter {
      decltype(&cmark_node_free) fnFree{};

      void operator()(cmark_node* pNode) const noexcept {
         if(pNode != nullptr && fnFree != nullptr) {
            fnFree(pNode);
            }
         }
      };

   struct HtmlDeleter {
      cmark_mem* pMemory{};

      void operator()(char* szHtml) const noexcept {
         if(szHtml != nullptr &&
            pMemory != nullptr &&
            pMemory->free != nullptr) {
            pMemory->free(szHtml);
            }
         }
      };

   using parser_ptr_ty =
      std::unique_ptr<cmark_parser, ParserDeleter>;
   using node_ptr_ty =
      std::unique_ptr<cmark_node, NodeDeleter>;
   using html_ptr_ty =
      std::unique_ptr<char, HtmlDeleter>;

   parser_ptr_ty upParser{
      cmark_parser_new(0),
      ParserDeleter{ cmark_parser_free }
      };

   if(!upParser) {
      throw std::runtime_error{
         "cmark-gfm parser could not be created"
         };
      }

   constexpr std::array<char const*, 5U> aExtensionNames{
      "table",
      "tasklist",
      "strikethrough",
      "autolink",
      "tagfilter"
      };

   for(char const* const szExtension : aExtensionNames) {
      // Extension objects are owned by cmark-gfm. The parser only borrows them.
      cmark_syntax_extension* const pExtension =
         cmark_find_syntax_extension(szExtension);

      if(pExtension == nullptr ||
         cmark_parser_attach_syntax_extension(upParser.get(), pExtension) == 0) {
         throw std::runtime_error{
            std::string{
               "cmark-gfm extension could not be attached: "
               } + szExtension
            };
         }
      }

   cmark_parser_feed(
      upParser.get(),
      svPreparedMarkdown.data(),
      svPreparedMarkdown.size()
      );

   node_ptr_ty upDocument{
      cmark_parser_finish(upParser.get()),
      NodeDeleter{ cmark_node_free }
      };

   if(!upDocument) {
      throw std::runtime_error{
         "cmark-gfm did not return a document"
         };
      }

   // The extension list belongs to the parser and is only borrowed here.
   cmark_llist* const pExtensions =
      cmark_parser_get_syntax_extensions(upParser.get());

   html_ptr_ty upHtml{
      cmark_render_html(
         upDocument.get(),
         0,
         pExtensions
         ),
      HtmlDeleter{ pMemory }
      };

   if(!upHtml) {
      throw std::runtime_error{
         "cmark-gfm HTML rendering failed"
         };
      }

   std::string strHtml{ upHtml.get() };
   ApplyTocHtml(
      strHtml,
      aToc
      );

   return MarkdownRenderResult{
      .strHtml = std::move(strHtml),
      .aFeatures = MarkdownRenderer::Analyze(svMarkdown)
      };
   }

} // namespace


MarkdownFeature MarkdownRenderer::Analyze(
   std::string_view const svMarkdown
) noexcept {
   MarkdownFeature aFeatures = MarkdownFeature::none;
   std::size_t uPosition{};
   std::string_view constexpr svFence{ "\x60\x60\x60" };

   while(
      (uPosition = svMarkdown.find(svFence, uPosition)) !=
      std::string_view::npos
   ) {
      std::size_t const uLanguageBegin =
         uPosition + svFence.size();
      std::size_t const uLineEnd =
         svMarkdown.find_first_of("\r\n", uLanguageBegin);

      std::string_view const svLanguage =
         TrimHorizontalWhitespace(
            svMarkdown.substr(
               uLanguageBegin,
               (
                  uLineEnd == std::string_view::npos
                     ? svMarkdown.size()
                     : uLineEnd
                  ) - uLanguageBegin
               )
            );

      if(svLanguage == "mermaid") {
         aFeatures |= MarkdownFeature::mermaid;
         }
      else if(!svLanguage.empty()) {
         aFeatures |= MarkdownFeature::syntaxHighlighting;
         }

      uPosition =
         uLineEnd == std::string_view::npos
            ? svMarkdown.size()
            : uLineEnd;
      }

   if(ContainsMath(svMarkdown)) {
      aFeatures |= MarkdownFeature::mathJax;
      }

   return aFeatures;
   }


void MarkdownRenderer::Validate(
   std::filesystem::path const& aRuntimeDirectory
) {
   (void)aRuntimeDirectory;
   cmark_gfm_core_extensions_ensure_registered();
   if(cmark_get_default_mem_allocator() == nullptr) {
      throw std::runtime_error{ "cmark-gfm allocator is unavailable" };
      }
   }


MarkdownRenderResult MarkdownRenderer::Render(
   std::filesystem::path const& aRuntimeDirectory,
   std::string_view const svMarkdown
) {
   return RenderMarkdown(aRuntimeDirectory, svMarkdown);
   }


MarkdownRenderResult MarkdownRenderer::RenderFile(
   std::filesystem::path const& aRuntimeDirectory,
   std::filesystem::path const& aFile
) {
   return RenderMarkdown(
      aRuntimeDirectory,
      ReadMarkdown(aFile)
      );
   }

} // namespace buildengine_tests::docu
