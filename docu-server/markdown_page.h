#pragma once
#include "markdown_renderer.h"
#include <sstream>
#include <string>
#include <string_view>
namespace buildengine_tests::docu {
inline std::string PageEscape(std::string_view sv) {
   std::string str;
   for(char ch:sv) {
      switch(ch) {
         case '&': str+="&amp;"; break;
         case '<': str+="&lt;"; break;
         case '>': str+="&gt;"; break;
         case '"': str+="&quot;"; break;
         default: str+=ch; break;
         }
      }
   return str;
   }
[[nodiscard]] inline std::string Page(
   std::string_view const svTitle,
   std::string_view const svBody,
   MarkdownFeature const aFeatures,
   bool const boDocument,
   bool const boDialog = false
) {
   bool const boHighlight = HasMarkdownFeature(
      aFeatures,
      MarkdownFeature::syntaxHighlighting
      );
   bool const boMermaid = HasMarkdownFeature(
      aFeatures,
      MarkdownFeature::mermaid
      );
   bool const boMathJax = HasMarkdownFeature(
      aFeatures,
      MarkdownFeature::mathJax
      );

   std::ostringstream osHtml;

   osHtml
      << "<!doctype html><html lang=\"en\"><head>"
      << "<meta charset=\"utf-8\">"
      << "<meta name=\"viewport\" "
         "content=\"width=device-width,initial-scale=1\">"
      << "<title>" << PageEscape(svTitle) << "</title>";

   if(boDialog) {
      osHtml << "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; script-src 'self' file: 'unsafe-inline'; style-src 'self' file: 'unsafe-inline'; img-src data:; connect-src 'none'; object-src 'none'; frame-src 'none'; form-action 'none'; base-uri 'none'\">";
      }

   if(boHighlight) {
      osHtml
         << "<link rel=\"stylesheet\" "
            "href=\"/docs/Docs/js/github.min.css\">";
      }

   osHtml
      << "<style>"
      << ":root{font-family:Inter,Segoe UI,Arial,sans-serif;"
         "color:#172033;background:#f4f7fb}"
      << "*{box-sizing:border-box}"
      << "body{margin:0;min-height:100vh;background:#f4f7fb;color:#172033}"
      << "header{position:sticky;top:0;z-index:3;background:#172033;"
         "color:white;padding:10px 24px;box-shadow:0 8px 24px rgba(15,23,42,.12)}"
      << ".nav{max-width:1280px;margin:auto;display:flex;align-items:center;"
         "gap:8px;flex-wrap:wrap}"
      << ".brand{font-weight:750;margin-right:12px}"
      << ".nav a,.print-button{border:1px solid #48627f;border-radius:8px;"
         "padding:6px 11px;color:#e8f1ff;background:#27384e;text-decoration:none;"
         "font:inherit;font-weight:600;cursor:pointer}"
      << ".print-button{margin-left:auto}"
      << "main{padding:28px;max-width:1280px;margin:auto}"
      << ".hero{padding:22px 26px;border-radius:16px;background:#274568;"
         "color:white;margin-bottom:20px}"
      << ".markdown{background:white;border:1px solid #d9e2ef;border-radius:14px;"
         "padding:30px;box-shadow:0 8px 24px rgba(15,23,42,.06);line-height:1.65}"
      << ".markdown h1{border-bottom:1px solid #d9e2ef;padding-bottom:.35em}"
      << ".markdown blockquote{margin-left:0;border-left:4px solid #94a3b8;"
         "padding-left:16px;color:#475569}"
      << ".markdown-toc{margin:1.25rem 0 2rem;padding:16px 20px;"
         "border:1px solid #d9e2ef;border-radius:10px;background:#f8fafc}"
      << ".markdown-toc h2{margin-top:0}"
      << ".markdown-toc ul{margin:.35rem 0 .35rem 1.2rem;padding-left:1rem}"
      << ".markdown-back-to-toc{font-size:.9rem;margin:.2rem 0 .5rem}"
      << ".markdown-back-to-toc a{text-decoration:none}"
      << ".markdown code{font-family:Consolas,monospace}"
      << ".markdown pre{position:relative;overflow:auto;background:#f8fafc;"
         "border:1px solid #e2e8f0;border-radius:10px;padding:14px}"
      << ".markdown pre.copyable-code{padding-top:42px}"
      << ".copy-code-button{position:absolute;right:8px;top:8px;"
         "border:1px solid #94a3b8;border-radius:6px;background:white;"
         "padding:4px 9px;font:600 12px Segoe UI,Arial,sans-serif;cursor:pointer}"
      << ".markdown table{border-collapse:collapse;width:100%;margin:16px 0}"
      << ".markdown th,.markdown td{border:1px solid #d9e2ef;padding:8px 10px;"
         "text-align:left;vertical-align:top}"
      << ".markdown img{max-width:100%;height:auto}"
      << ".markdown .mermaid{margin:1.25rem 0;display:flex;justify-content:center;"
         "overflow:auto}"
      << ".markdown .mermaid svg{display:block;max-width:100%!important;"
         "height:auto!important;margin:0 auto}"
      << ".doc-list{background:white;border:1px solid #d9e2ef;border-radius:14px;"
         "padding:22px;box-shadow:0 8px 24px rgba(15,23,42,.06)}"
      << ".doc-list li{margin:.45rem 0}"
      << "@media print{"
         "@page{margin:15mm}"
         "header,.hero,.print-button,.copy-code-button,.markdown-toc,"
         ".markdown-back-to-toc{display:none!important}"
         "body{background:white;color:black}"
         "main{max-width:none;padding:0;margin:0}"
         ".markdown{border:0;border-radius:0;box-shadow:none;padding:0}"
         ".markdown pre,.markdown table,.markdown blockquote,.markdown .mermaid{"
         "break-inside:avoid;page-break-inside:avoid}"
         ".markdown a{color:black;text-decoration:none}"
         ".markdown a[href]:after{content:\" (\" attr(href) \")\";"
         "font-size:.8em;word-break:break-all}"
         ".markdown a[href^=\"#\"]:after{content:\"\"}"
         "}"
      << "</style></head><body>";
   if(!boDialog) {
      osHtml << "<header><nav class=\"nav\">"
      << "<span class=\"brand\">BuildEngine Tests Documentation</span>"
      << "<a href=\"/docs/\">Documents</a>";

   if(boDocument) {
      osHtml
         << "<button id=\"print-document\" class=\"print-button\" "
            "type=\"button\">Print</button>";
      }

   osHtml << "</nav></header>";
      }
   osHtml << "<main>"
      << svBody
      << "</main>";

   if(boMathJax) {
      osHtml
         << "<script>"
            "window.MathJax={tex:{inlineMath:[[\'$\',\'$\'],"
            "[\'\\\\(\',\'\\\\)\']],displayMath:[[\'$$\',\'$$\'],"
            "[\'\\\\[\',\'\\\\]\']]},svg:{fontCache:\'global\'}};"
            "</script>"
         << "<script defer src=\"/docs/Docs/js/mathjax-tex-svg.js\"></script>";
      }

   if(boHighlight) {
      osHtml
         << "<script defer src=\"/docs/Docs/js/highlight.min.js\"></script>"
         << "<script>"
            "window.addEventListener(\'DOMContentLoaded\',()=>{"
            "if(window.hljs)window.hljs.highlightAll();});"
            "</script>";
      }

   if(boMermaid) {
      osHtml
         << "<script defer src=\"/docs/Docs/js/mermaid.min.js\"></script>"
         << "<script>"
            "window.addEventListener(\'DOMContentLoaded\',async()=>{"
            "document.querySelectorAll(\'pre code.language-mermaid\')"
            ".forEach((code)=>{const div=document.createElement(\'div\');"
            "div.className=\'mermaid\';div.textContent=code.textContent;"
            "code.parentElement.replaceWith(div);});"
            "if(window.mermaid){window.mermaid.initialize({startOnLoad:false,"
            "securityLevel:\'strict\'});"
            "await window.mermaid.run({querySelector:\'.mermaid\'});}});"
            "</script>";
      }

   osHtml << "<script defer src=\"/docs/Docs/js/docu_client.js\"></script>";
   if(boDialog) osHtml << "<script>window.addEventListener('load',()=>window.scrollTo(0,document.body.scrollHeight));</script>";
   osHtml << "</body></html>";
   auto strPage=osHtml.str();
   if(boDialog) {
      std::string_view constexpr svPrefix="/docs/Docs/js/";
      for(std::size_t uPos=0;(uPos=strPage.find(svPrefix,uPos))!=std::string::npos;) {
         strPage.replace(uPos,svPrefix.size(),"js/");
         uPos+=3;
         }
      }
   return strPage;
   }
}
