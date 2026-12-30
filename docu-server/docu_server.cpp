// SPDX-FileCopyrightText: 2021 - 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0

/**
\file docu_server.cpp
\brief HTTP delivery and browser page assembly for BuildEngine-Tests documentation.
*/

#include "docu_server.h"
#include "markdown_renderer.h"
#include "markdown_page.h"

#include <boost/asio.hpp>
#include <boost/beast.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <print>
#include <ranges>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace buildengine_tests::docu {
namespace {

namespace asio = boost::asio;
namespace beast = boost::beast;
namespace http = beast::http;
using tcp = asio::ip::tcp;


[[nodiscard]] std::string HtmlEscape(
   std::string_view const svText
) {
   std::string strResult;
   strResult.reserve(svText.size());

   for(char const chValue : svText) {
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


[[nodiscard]] std::string Lower(
   std::string strValue
) {
   std::ranges::transform(
      strValue,
      strValue.begin(),
      [](unsigned char const chValue) {
         return static_cast<char>(std::tolower(chValue));
         }
      );

   return strValue;
   }


[[nodiscard]] std::string ContentType(
   std::filesystem::path const& aFile
) {
   std::string const strExtension =
      Lower(aFile.extension().string());

   if(strExtension == ".html" || strExtension == ".htm") {
      return "text/html; charset=utf-8";
      }
   if(strExtension == ".css") {
      return "text/css; charset=utf-8";
      }
   if(strExtension == ".js" || strExtension == ".mjs") {
      return "text/javascript; charset=utf-8";
      }
   if(strExtension == ".svg") {
      return "image/svg+xml";
      }
   if(strExtension == ".png") {
      return "image/png";
      }
   if(strExtension == ".jpg" || strExtension == ".jpeg") {
      return "image/jpeg";
      }
   if(strExtension == ".gif") {
      return "image/gif";
      }
   if(strExtension == ".webp") {
      return "image/webp";
      }
   if(strExtension == ".pdf") {
      return "application/pdf";
      }

   return "application/octet-stream";
   }


[[nodiscard]] std::string PercentDecode(
   std::string_view const svValue
) {
   auto const fnHex = [](char const chValue) -> int {
      if(chValue >= '0' && chValue <= '9') {
         return chValue - '0';
         }
      if(chValue >= 'a' && chValue <= 'f') {
         return chValue - 'a' + 10;
         }
      if(chValue >= 'A' && chValue <= 'F') {
         return chValue - 'A' + 10;
         }
      return -1;
      };

   std::string strResult;
   strResult.reserve(svValue.size());

   for(std::size_t uIndex{}; uIndex < svValue.size(); ++uIndex) {
      if(svValue[uIndex] == '%' && uIndex + 2U < svValue.size()) {
         int const iHigh = fnHex(svValue[uIndex + 1U]);
         int const iLow = fnHex(svValue[uIndex + 2U]);

         if(iHigh >= 0 && iLow >= 0) {
            strResult += static_cast<char>((iHigh << 4) | iLow);
            uIndex += 2U;
            continue;
            }
         }

      strResult += svValue[uIndex];
      }

   return strResult;
   }


[[nodiscard]] std::string PercentEncode(
   std::string_view const svValue
) {
   constexpr char szHex[] = "0123456789ABCDEF";
   std::string strResult;

   for(unsigned char const chValue : svValue) {
      bool const boSafe =
         std::isalnum(chValue) != 0 ||
         chValue == '-' ||
         chValue == '_' ||
         chValue == '.' ||
         chValue == '/' ||
         chValue == '~';

      if(boSafe) {
         strResult += static_cast<char>(chValue);
         }
      else {
         strResult += '%';
         strResult += szHex[(chValue >> 4) & 0x0f];
         strResult += szHex[chValue & 0x0f];
         }
      }

   return strResult;
   }


[[nodiscard]] std::string_view WithoutQuery(
   std::string_view const svTarget
) noexcept {
   std::size_t const uQuestion = svTarget.find('?');
   return svTarget.substr(0U, uQuestion);
   }


[[nodiscard]] std::string HostNameOnly(
   std::string_view const svHost
) {
   std::string strHost{ svHost };

   while(!strHost.empty() &&
         std::isspace(
            static_cast<unsigned char>(strHost.front())
            ) != 0) {
      strHost.erase(strHost.begin());
      }

   while(!strHost.empty() &&
         std::isspace(
            static_cast<unsigned char>(strHost.back())
            ) != 0) {
      strHost.pop_back();
      }

   if(strHost.empty()) {
      return strHost;
      }

   if(strHost.front() == '[') {
      std::size_t const uClose = strHost.find(']');
      if(uClose != std::string::npos) {
         return Lower(
            strHost.substr(
               1U,
               uClose - 1U
               )
            );
         }
      }

   std::size_t const uFirstColon = strHost.find(':');
   std::size_t const uLastColon = strHost.rfind(':');

   if(uFirstColon != std::string::npos &&
      uFirstColon == uLastColon) {
      strHost.resize(uFirstColon);
      }

   return Lower(std::move(strHost));
   }


[[nodiscard]] bool IsLoopbackName(
   std::string_view const svHost
) noexcept {
   return svHost == "localhost" ||
          svHost == "127.0.0.1" ||
          svHost == "::1";
   }


[[nodiscard]] bool HostAllowed(
   http::request<http::string_body> const& aRequest,
   ServerConfiguration const& aConfiguration
) {
   auto const svHost =
      aRequest[http::field::host];

   std::string const strHost =
      HostNameOnly(
         std::string_view{
            svHost.data(),
            svHost.size()
            }
         );

   if(strHost.empty()) {
      return false;
      }

   std::string const strServerName =
      Lower(aConfiguration.strServerName);
   std::string const strBindAddress =
      Lower(aConfiguration.strBindAddress);

   if(strHost == strServerName ||
      strHost == strBindAddress) {
      return true;
      }

   boost::system::error_code aAddressError;
   asio::ip::address const aAddress =
      asio::ip::make_address(
         aConfiguration.strBindAddress,
         aAddressError
         );

   return !aAddressError &&
          aAddress.is_loopback() &&
          IsLoopbackName(strHost);
   }


[[nodiscard]] std::filesystem::path SafeRelativeFile(
   std::filesystem::path const& aRoot,
   std::string_view const svRequestPath
) {
   std::string const strDecoded = PercentDecode(svRequestPath);
   std::filesystem::path aRelative;

   std::size_t uStart{};
   while(uStart < strDecoded.size()) {
      while(uStart < strDecoded.size() && strDecoded[uStart] == '/') {
         ++uStart;
         }

      if(uStart >= strDecoded.size()) {
         break;
         }

      std::size_t const uEnd = strDecoded.find('/', uStart);
      std::string const strSegment =
         strDecoded.substr(
            uStart,
            uEnd == std::string::npos
               ? std::string::npos
               : uEnd - uStart
            );

      if(strSegment.empty() ||
         strSegment == "." ||
         strSegment == ".." ||
         strSegment.find('\\') != std::string::npos ||
         strSegment.find(':') != std::string::npos) {
         throw std::runtime_error{
            "invalid documentation path"
            };
         }

      aRelative /= strSegment;

      if(uEnd == std::string::npos) {
         break;
         }

      uStart = uEnd + 1U;
      }

   return (aRoot / aRelative).lexically_normal();
   }


[[nodiscard]] std::string DocumentPage(
   std::filesystem::path const& aRuntimeDirectory,
   std::filesystem::path const& aFile
) {
   MarkdownRenderResult const aRendered =
      MarkdownRenderer::RenderFile(
         aRuntimeDirectory,
         aFile
         );

   std::ostringstream osBody;
   osBody
      << "<section class=\"hero\"><h1>"
      << HtmlEscape(aFile.filename().string())
      << "</h1><p>Rendered directly from the BuildEngine-Tests Markdown source.</p>"
      << "</section><article class=\"markdown\">"
      << aRendered.strHtml
      << "</article>";

   return Page(
      aFile.filename().string(),
      osBody.str(),
      aRendered.aFeatures,
      true
      );
   }


/** Read-only view of the database examples' C++ and SQL source. */
[[nodiscard]] std::string SourcePage(std::filesystem::path const& aFile) {
   if(std::filesystem::file_size(aFile) > 1024U * 1024U) {
      throw std::runtime_error{ "source file exceeds 1 MiB" };
      }
   std::ifstream isFile{ aFile, std::ios::binary };
   if(!isFile) {
      throw std::runtime_error{ "cannot open test source: " + aFile.string() };
      }
   std::string const strSource{
      std::istreambuf_iterator<char>{ isFile },
      std::istreambuf_iterator<char>{}
      };
   std::string const strLanguage =
      Lower(aFile.extension().string()) == ".sql" ? "sql" : "cpp";
   std::ostringstream osBody;
   osBody << "<section class=\"hero\"><h1>"
      << HtmlEscape(aFile.filename().string())
      << "</h1><p>Read-only test source; not executed by the server.</p>"
      << "</section><article class=\"markdown\"><pre><code class=\"language-"
      << strLanguage << "\">" << HtmlEscape(strSource)
      << "</code></pre></article>";
   return Page(aFile.filename().string(), osBody.str(),
      MarkdownFeature::syntaxHighlighting, true);
   }


[[nodiscard]] std::string IndexPage(
   std::filesystem::path const& aDocsRoot
) {
   std::vector<std::filesystem::path> vecDocuments;

   std::filesystem::recursive_directory_iterator aIterator { aDocsRoot };
   std::filesystem::recursive_directory_iterator const aEnd;
   for(; aIterator != aEnd; ++aIterator) {
      auto const& aEntry = *aIterator;
      if(aEntry.is_directory()) {
         std::string const strFolder = aEntry.path().filename().string();
         if(strFolder == "bootstrap" || strFolder == "cmake" ||
            strFolder == "cache" || strFolder == "docs" ||
            strFolder == "build" ||
            strFolder == ".git") {
            aIterator.disable_recursion_pending();
            }
         continue;
         }
      if(!aEntry.is_regular_file()) {
         continue;
         }

      std::string const strExtension =
         Lower(aEntry.path().extension().string());

      if(strExtension == ".md" &&
         aEntry.path().lexically_normal().string().find("\\.bootstrap\\") == std::string::npos) {
         vecDocuments.emplace_back(
            std::filesystem::relative(
               aEntry.path(),
               aDocsRoot
               )
            );
         }
      }

   std::ranges::sort(vecDocuments);

   std::ostringstream osBody;
   osBody
      << "<section class=\"hero\"><h1>BuildEngine Tests Documentation</h1>"
      << "<p>Documentation and test reports from BuildEngine-Tests.</p></section>";

   osBody << "<section class=\"doc-list\"><h2>Start here</h2><ul>"
      << "<li><a href=\"/docs/Docs/start/README.md\">Test documentation overview</a></li>"
      << "</ul></section>";
   // Logical category: keep independent project directories and build paths.
   osBody << "<section class=\"doc-list\"><h2>adecc-core-lib</h2><ul>"
      << "<li><a href=\"/docs/Docs/start/adecc-core-lib.md\">Test overview</a></li>"
      << "<li><a href=\"/docs/ProjectionTest/Description.md\">Structural Tuple Projection Tests</a></li>"
      << "<li><a href=\"/docs/GeneratorTest/Description.md\">Generator and Range Tests</a></li>"
      << "<li><a href=\"/docs/PolicyTest/Description.md\">C++ Domain Policy Acceptance Suite</a></li>"
      << "<li><a href=\"/docs/CompareTest/Description.md\">CompareTest</a></li>"
      << "<li><a href=\"/docs/database/README.md\">Database overview</a></li>"
      << "<li><a href=\"/docs/database/common/README.md\">Shared C++23 tests</a></li>"
      << "<li><a href=\"/docs/database/common/original/README.md\">Original Test.zip sources</a></li>"
      << "<li><a href=\"/docs/database/mssql/Description.md\">MSSQL</a></li>"
      << "<li><a href=\"/docs/database/postgre/Description.md\">PostgreSQL</a></li>"
      << "<li><a href=\"/docs/database/mariadb/Description.md\">MariaDB</a></li>"
      << "</ul></section>";

    if(std::filesystem::is_regular_file(aDocsRoot / "graphics" / "README.md")) {
       osBody << "<section class=\"doc-list\"><h2>Graphics showcases</h2><ul>"
          << "<li><a href=\"/docs/graphics/README.md\">Graphics overview</a></li>"
          << "<li><a href=\"/docs/graphics/imgui-neon-lab/Description.md\">ImGui Neon Constellation</a></li>"
          << "<li><a href=\"/docs/graphics/implot-signal-theater/Description.md\">ImPlot Signal Theater</a></li>"
          << "<li><a href=\"/docs/graphics/matplot-chaos-atlas/Description.md\">Matplot++ Chaos Atlas</a></li>"
          << "</ul></section>";
       }

    osBody << "<section class=\"doc-list\"><h2>Project licenses and SBOMs</h2><ul>";
    for(std::filesystem::path const& aDocument : vecDocuments) {
       if(aDocument.filename() != "Description.md") {
          continue;
          }
       std::filesystem::path const aProject = aDocument.parent_path();
       // A directory category is not an executable and must not generate
       // non-existent LICENSE.md or SBOM.md links.
       if(!std::filesystem::is_regular_file(aDocsRoot / aProject / "LICENSE.md") ||
          !std::filesystem::is_regular_file(aDocsRoot / aProject / "SBOM.md")) {
          continue;
          }
       osBody << "<li><strong>" << HtmlEscape(aProject.generic_string())
          << "</strong>: <a href=\"/docs/"
          << PercentEncode((aProject / "LICENSE.md").generic_string())
          << "\">License</a> | <a href=\"/docs/"
          << PercentEncode((aProject / "SBOM.md").generic_string())
          << "\">CycloneDX SBOM</a></li>";
       }
    osBody << "</ul></section>";
    std::string strCurrentCategory;

   for(std::filesystem::path const& aDocument : vecDocuments) {
      std::string const strPath = aDocument.generic_string();
      std::string strCategory =
         aDocument.parent_path().generic_string();

      if(strCategory.empty()) {
         strCategory = "overview";
         }

      if(strCategory != strCurrentCategory) {
         if(!strCurrentCategory.empty()) {
            osBody << "</ul></section>";
            }

         strCurrentCategory = strCategory;
         osBody
            << "<section class=\"doc-list\"><h2>"
            << HtmlEscape(strCurrentCategory)
            << "</h2><ul>";
         }

      osBody
         << "<li><a href=\"/docs/"
         << PercentEncode(strPath)
         << "\">"
         << HtmlEscape(aDocument.filename().string())
         << "</a></li>";
      }

   if(!strCurrentCategory.empty()) {
      osBody << "</ul></section>";
      }

   return Page(
      "BuildEngine Tests Documentation",
      osBody.str(),
      MarkdownFeature::none,
      false
      );
   }


template <typename stream_ty>
void WriteHtml(
   stream_ty& aStream,
   http::request<http::string_body> const& aRequest,
   http::status const aStatus,
   std::string strBody
) {
   http::response<http::string_body> aResponse{
      aStatus,
      aRequest.version()
      };

   aResponse.set(http::field::server, "BuildEngineTestDocServer");
   aResponse.set(
      http::field::content_type,
      "text/html; charset=utf-8"
      );
   aResponse.keep_alive(false);
   aResponse.body() = std::move(strBody);
   aResponse.prepare_payload();

   http::write(aStream, aResponse);
   }


template <typename stream_ty>
void WriteTextError(
   stream_ty& aStream,
   http::request<http::string_body> const& aRequest,
   http::status const aStatus,
   std::string_view const svMessage
) {
   http::response<http::string_body> aResponse{
      aStatus,
      aRequest.version()
      };

   aResponse.set(http::field::server, "BuildEngineTestDocServer");
   aResponse.set(
      http::field::content_type,
      "text/plain; charset=utf-8"
      );
   aResponse.keep_alive(false);
   aResponse.body() = std::string{ svMessage } + "\n";
   aResponse.prepare_payload();

   http::write(aStream, aResponse);
   }


template <typename stream_ty>
void WriteFile(
   stream_ty& aStream,
   http::request<http::string_body> const& aRequest,
   std::filesystem::path const& aFile
) {
   beast::error_code aError;
   http::file_body::value_type aBody;

   std::string const strFile = aFile.string();
   aBody.open(
      strFile.c_str(),
      beast::file_mode::scan,
      aError
      );

   if(aError) {
      throw std::runtime_error{
         "documentation asset could not be opened"
         };
      }

   std::uint64_t const uSize = aBody.size();

   http::response<http::file_body> aResponse{
      std::piecewise_construct,
      std::make_tuple(std::move(aBody)),
      std::make_tuple(
         http::status::ok,
         aRequest.version()
         )
      };

   aResponse.set(http::field::server, "BuildEngineTestDocServer");
   aResponse.set(
      http::field::content_type,
      ContentType(aFile)
      );
   aResponse.content_length(uSize);
   aResponse.keep_alive(false);

   http::write(aStream, aResponse);
   }

} // namespace


DocuServer::DocuServer(
   ServerConfiguration aNewConfiguration
)
   : aConfiguration{ std::move(aNewConfiguration) } {
   aConfiguration.aRepositoryRoot =
      std::filesystem::absolute(
         aConfiguration.aRepositoryRoot
         ).lexically_normal();

   aConfiguration.aRuntimeDirectory =
      std::filesystem::absolute(
         aConfiguration.aRuntimeDirectory
         ).lexically_normal();

   std::filesystem::path const aDocsRoot =
      aConfiguration.aRepositoryRoot;

   if(!std::filesystem::is_directory(aDocsRoot)) {
      throw std::runtime_error{
         "BuildEngine-Tests root directory is missing: " +
         aDocsRoot.string()
         };
      }

   MarkdownRenderer::Validate(
      aConfiguration.aRuntimeDirectory
      );
   }


void DocuServer::Run() {
   std::filesystem::path const aDocsRoot =
      aConfiguration.aRepositoryRoot;

   asio::io_context aContext{ 1 };

   boost::system::error_code aAddressError;
   asio::ip::address const aAddress =
      asio::ip::make_address(
         aConfiguration.strBindAddress,
         aAddressError
         );

   if(aAddressError) {
      throw std::runtime_error{
         "server address must be an IP address"
         };
      }

   if(aAddress.is_unspecified() ||
      aAddress.is_multicast()) {
      throw std::runtime_error{
         "server address must identify one concrete interface"
         };
      }

   tcp::endpoint const aEndpoint{
      aAddress,
      aConfiguration.uPort
      };

   tcp::acceptor aAcceptor{
      aContext,
      aEndpoint
      };

   std::println(
      "BuildEngineTestDocServer: http://{}:{}/docs/",
      aConfiguration.strBindAddress,
      aConfiguration.uPort
      );

   for(;;) {
      tcp::socket aSocket{ aContext };
      aAcceptor.accept(aSocket);

      try {
         beast::flat_buffer aBuffer;
         http::request<http::string_body> aRequest;
         http::read(
            aSocket,
            aBuffer,
            aRequest
            );

         if(aRequest.method() != http::verb::get) {
            WriteTextError(
               aSocket,
               aRequest,
               http::status::method_not_allowed,
               "only GET is supported"
               );
            }
         else if(!HostAllowed(
            aRequest,
            aConfiguration
            )) {
            WriteTextError(
               aSocket,
               aRequest,
               http::status::bad_request,
               "invalid Host header"
               );
            }
         else {
            std::string const strTarget{
               aRequest.target().data(),
               aRequest.target().size()
               };
            std::string_view const svPath =
               WithoutQuery(strTarget);

            if(svPath == "/" ||
               svPath == "/docs" ||
               svPath == "/docs/") {
               WriteHtml(
                  aSocket,
                  aRequest,
                  http::status::ok,
                  IndexPage(aDocsRoot)
                  );
               }
            else if(svPath.starts_with("/docs/")) {
               std::filesystem::path const aFile =
                  SafeRelativeFile(
                     aDocsRoot,
                     svPath.substr(6U)
                     );

               if(!std::filesystem::is_regular_file(aFile)) {
                  WriteTextError(
                     aSocket,
                     aRequest,
                     http::status::not_found,
                     "test document not found"
                     );
                  }
               else if(Lower(aFile.extension().string()) == ".md") {
                  WriteHtml(
                     aSocket,
                     aRequest,
                     http::status::ok,
                     DocumentPage(
                        aConfiguration.aRuntimeDirectory,
                        aFile
                        )
                     );
                  }
               else if(svPath.starts_with("/docs/database/") &&
                        (Lower(aFile.extension().string()) == ".cpp" ||
                         Lower(aFile.extension().string()) == ".h" ||
                         Lower(aFile.extension().string()) == ".hpp" ||
                         Lower(aFile.extension().string()) == ".sql")) {
                   WriteHtml(aSocket, aRequest, http::status::ok,
                      SourcePage(aFile));
                   }
                else if(svPath.starts_with("/docs/Docs/js/") ||
                       svPath.starts_with("/docs/Docs/images/") ||
                       (Lower(aFile.extension().string()) == ".json" &&
                        aFile.filename().string().starts_with("SBOM-"))) {
                  WriteFile(aSocket, aRequest, aFile);
                  }
               else {
                  WriteTextError(aSocket, aRequest, http::status::forbidden,
                     "only Markdown, test SBOM and documentation assets are served");
                  }
               }
            else if(
               svPath.size() > 1U &&
               svPath.find('/', 1U) == std::string_view::npos
            ) {
               // Root-level Markdown remains addressable so documents moved
               // to Docs can still reference ../bootstrap_readme.md.
               std::filesystem::path const aFile =
                  SafeRelativeFile(
                     aConfiguration.aRepositoryRoot,
                     svPath.substr(1U)
                     );

               if(std::filesystem::is_regular_file(aFile) &&
                  Lower(aFile.extension().string()) == ".md") {
                  WriteHtml(
                     aSocket,
                     aRequest,
                     http::status::ok,
                     DocumentPage(
                        aConfiguration.aRuntimeDirectory,
                        aFile
                        )
                     );
                  }
               else {
                  WriteTextError(
                     aSocket,
                     aRequest,
                     http::status::not_found,
                     "route not found"
                     );
                  }
               }
            else {
               WriteTextError(
                  aSocket,
                  aRequest,
                  http::status::not_found,
                  "route not found"
                  );
               }
            }
         }
      catch(std::exception const& aException) {
         try {
            http::request<http::string_body> const aSynthetic{
               http::verb::get,
               "/",
               11
               };

            WriteTextError(
               aSocket,
               aSynthetic,
               http::status::internal_server_error,
               aException.what()
               );
            }
         catch(...) {
            }
         }

      beast::error_code aShutdownError;
      aSocket.shutdown(
         tcp::socket::shutdown_send,
         aShutdownError
         );
      }
   }

} // namespace buildengine_tests::docu
