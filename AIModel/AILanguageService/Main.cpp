#include <llama.h>
#include <ggml-backend.h>
#include <chrono>
#include <charconv>
#include <cmath>
#include <functional>
#include <string_view>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace net = boost::asio;
namespace beast = boost::beast;
namespace http = beast::http;
using json = nlohmann::json;

namespace {

/** \brief Owns the process-wide inference backend.
    \details Models and contexts must be destroyed before this object. */
struct Backend {
   Backend() { llama_backend_init(); }
   ~Backend() { llama_backend_free(); }
   Backend(Backend const&) = delete;
   Backend& operator=(Backend const&) = delete;
   };

using clock_ty = std::chrono::steady_clock;

double Seconds(clock_ty::time_point aStart) {
   return std::chrono::duration<double>(clock_ty::now() - aStart).count();
   }

void ListDevices() {
   for(std::size_t u = 0; u < ggml_backend_dev_count(); ++u) {
      auto aDevice = ggml_backend_dev_get(u);
      std::size_t uFree {}, uTotal {};
      ggml_backend_dev_memory(aDevice, &uFree, &uTotal);
      auto aRegistry = ggml_backend_dev_backend_reg(aDevice);
      std::cout << ggml_backend_dev_name(aDevice) << " | "
         << ggml_backend_dev_description(aDevice) << " | "
         << (aRegistry ? ggml_backend_reg_name(aRegistry) : "unknown")
         << " | free/total MiB: " << uFree / 1048576 << '/' << uTotal / 1048576 << std::endl;
      }
   }

using model_ptr = std::unique_ptr<llama_model, decltype(&llama_model_free)>;
using context_ptr = std::unique_ptr<llama_context, decltype(&llama_free)>;
using sampler_ptr = std::unique_ptr<llama_sampler, decltype(&llama_sampler_free)>;

/** \brief Generates one independent response.
    \details Uses the model chat template and clears the reusable context per request.
    \param pContext Reusable inference context.
    \param theEmit Optional cumulative output callback (internal; SSE emits UTF-8 deltas).
    \param theModel Loaded model.
    \param theRequest JSON containing messages and optional max_tokens.
    \returns Generated text and inference metrics.
    \throw std::runtime_error On inference or input failure. */
json Generate(llama_model* theModel, context_ptr& pContext, json const& theRequest,
   std::function<void(std::string const&)> const& theEmit = {}) {
   auto const aStart = clock_ty::now();
   std::cout << "Chat: tokenization" << std::endl;
   auto const& aMessages = theRequest.at("messages");
   if(!aMessages.is_array() || aMessages.empty() || aMessages.size() > 64)
      throw std::runtime_error("Invalid messages");
   std::vector<std::string> vecRoles, vecTexts;
   for(auto const& a : aMessages) {
      auto strRole = a.at("role").get<std::string>();
      auto strText = a.at("content").get<std::string>();
      if(strRole != "system" && strRole != "user" && strRole != "assistant")
         throw std::runtime_error("Invalid role");
      if(strText.find('\0') != std::string::npos)
         throw std::runtime_error("Embedded NUL");
      vecRoles.push_back(std::move(strRole));
      vecTexts.push_back(std::move(strText));
      }
   std::vector<llama_chat_message> vecMessages;
   for(std::size_t u = 0; u < vecRoles.size(); ++u)
      vecMessages.push_back({vecRoles[u].c_str(), vecTexts[u].c_str()});
   auto const* szTemplate = llama_model_chat_template(theModel, nullptr);
   if(!szTemplate) throw std::runtime_error("Model has no chat template");
   auto const iSize = llama_chat_apply_template(szTemplate, vecMessages.data(),
      vecMessages.size(), true, nullptr, 0);
   if(iSize <= 0 || iSize > 1048576) throw std::runtime_error("Chat template failed");
   std::string strPrompt(static_cast<std::size_t>(iSize) + 1, '\0');
   auto const iWritten = llama_chat_apply_template(szTemplate, vecMessages.data(),
      vecMessages.size(), true, strPrompt.data(), static_cast<int32_t>(strPrompt.size()));
   if(iWritten != iSize) throw std::runtime_error("Chat template size changed");
   auto const* pVocab = llama_model_get_vocab(theModel);
   auto const iTokens = llama_tokenize(pVocab, strPrompt.data(), iWritten, nullptr, 0, true, true);
   if(iTokens >= 0 || iTokens < -4096) throw std::runtime_error("Invalid prompt token count");
   std::vector<llama_token> vecTokens(static_cast<std::size_t>(-iTokens));
   if(llama_tokenize(pVocab, strPrompt.data(), iWritten, vecTokens.data(),
      -iTokens, true, true) != -iTokens) throw std::runtime_error("Tokenization failed");
   auto const iMax = theRequest.value("max_tokens", 256);
   if(iMax < 1 || iMax > 1024 || vecTokens.size() + static_cast<std::size_t>(iMax) > 4096)
      throw std::runtime_error("Context budget exceeded");
   auto const flTemperature = theRequest.value("temperature", 0.0f);
   auto const flTopP = theRequest.value("top_p", 0.95f);
   auto const iTopK = theRequest.value("top_k", 40);
   auto const uSeed = theRequest.value("seed", std::uint32_t{42});
   if(!std::isfinite(flTemperature) || flTemperature < 0 || flTemperature > 2 ||
      !std::isfinite(flTopP) || flTopP <= 0 || flTopP > 1 || iTopK < 1 || iTopK > 10000)
      throw std::runtime_error("Invalid sampling parameters");
   std::cout << "Prompt tokens: " << vecTokens.size() << "; context reset" << std::endl;
   llama_memory_clear(llama_get_memory(pContext.get()), true);
   sampler_ptr pSampler(flTemperature == 0 ? llama_sampler_init_greedy() :
      llama_sampler_chain_init(llama_sampler_chain_default_params()), llama_sampler_free);
   if(!pSampler) throw std::runtime_error("Sampler creation failed");
   if(flTemperature > 0) {
      auto Add = [&](llama_sampler* aSampler) {
         if(!aSampler) throw std::runtime_error("Sampler creation failed");
         llama_sampler_chain_add(pSampler.get(), aSampler);
         };
      Add(llama_sampler_init_top_k(iTopK));
      Add(llama_sampler_init_top_p(flTopP, 1));
      Add(llama_sampler_init_temp(flTemperature));
      Add(llama_sampler_init_dist(uSeed));
      }
   auto const aPromptStart = clock_ty::now();
   std::cout << "Prompt decode" << std::endl;
   std::unique_ptr<llama_batch_ext, decltype(&llama_batch_ext_free)> pBatch(
      llama_batch_ext_init(pContext.get()), llama_batch_ext_free);
   if(!pBatch) throw std::runtime_error("Batch creation failed");
   llama_pos iPosition = 0;
   for(auto const aToken : vecTokens) {
      auto const iIndex = llama_batch_ext_add_token(pBatch.get(), 0, aToken);
      if(iIndex < 0 || !llama_batch_ext_set_pos(pBatch.get(), iIndex, &iPosition) ||
         !llama_batch_ext_set_output_logits(pBatch.get(), iIndex,
            static_cast<std::size_t>(iPosition) + 1 == vecTokens.size()))
         throw std::runtime_error("Prompt batch construction failed");
      ++iPosition;
      }
   if(llama_process(pContext.get(), LLAMA_PROCESS_TYPE_DECODE, pBatch.get()) != 0)
      throw std::runtime_error("Prompt decode failed");
   auto const flPromptSeconds = Seconds(aPromptStart);
   std::cout << "Prompt seconds: " << flPromptSeconds << std::endl;
   auto const aGenerationStart = clock_ty::now();
   int iGenerated = 0;
   double flFirstToken = 0;
   bool bEog = false;
   std::string strAnswer;
   for(int i = 0; i < iMax; ++i) {
      auto aToken = llama_sampler_sample(pSampler.get(), pContext.get(), -1);
      if(llama_vocab_is_eog(pVocab, aToken)) { bEog = true; break; }
      ++iGenerated;
      if(iGenerated == 1) flFirstToken = Seconds(aStart);
      if(iGenerated == 1 || iGenerated % 16 == 0)
         std::cout << "Generated tokens: " << iGenerated << "; seconds: " << Seconds(aGenerationStart) << std::endl;
      std::array<char, 256> arrPiece {};
      auto iLength = llama_token_to_piece(pVocab, aToken, arrPiece.data(),
         static_cast<int32_t>(arrPiece.size()), 0, false);
      if(iLength < 0) {
         if(iLength < -65536) throw std::runtime_error("Token piece too large");
         std::string strPiece(static_cast<std::size_t>(-iLength), '\0');
         iLength = llama_token_to_piece(pVocab, aToken, strPiece.data(),
            static_cast<int32_t>(strPiece.size()), 0, false);
         if(iLength < 0) throw std::runtime_error("Token conversion failed");
         strAnswer.append(strPiece.data(), static_cast<std::size_t>(iLength));
         }
      else strAnswer.append(arrPiece.data(), static_cast<std::size_t>(iLength));
      if(theEmit) theEmit(strAnswer);
      if(i + 1 < iMax) {
         llama_batch_ext_clear(pBatch.get());
         auto const iIndex = llama_batch_ext_add_token(pBatch.get(), 0, aToken);
         if(iIndex < 0 || !llama_batch_ext_set_pos(pBatch.get(), iIndex, &iPosition) ||
            !llama_batch_ext_set_output_logits(pBatch.get(), iIndex, true))
            throw std::runtime_error("Generation batch construction failed");
         ++iPosition;
         if(llama_process(pContext.get(), LLAMA_PROCESS_TYPE_DECODE, pBatch.get()) != 0)
            throw std::runtime_error("Generation decode failed");
         }
      }
   auto const flSeconds = Seconds(aGenerationStart);
   std::cout << "Generated: " << iGenerated << "; tokens/s: "
      << (flSeconds > 0 ? iGenerated / flSeconds : 0.0)
      << "; total seconds: " << Seconds(aStart) << std::endl;
   return {{"content", strAnswer}, {"finish_reason", bEog ? "stop" : "length"},
      {"metrics", {{"prompt_tokens", vecTokens.size()}, {"generated_tokens", iGenerated},
         {"prompt_seconds", flPromptSeconds}, {"first_token_seconds", flFirstToken},
         {"generation_seconds", flSeconds}, {"tokens_per_second", flSeconds > 0 ? iGenerated / flSeconds : 0.0},
         {"total_seconds", Seconds(aStart)}}}};
   }
}

int main(int argc, char** argv) {
   try {
      Backend theBackend;
      if(argc == 2 && std::string_view(argv[1]) == "--list-devices") {
         ListDevices();
         return 0;
         }
      if(argc != 4 && argc != 5)
         throw std::runtime_error("Usage: AILanguageService model.gguf port gpu-layers [device-name]");
      auto Parse = [](std::string_view sv, char const* szName) {
         int iValue {};
         auto const aResult = std::from_chars(sv.data(), sv.data() + sv.size(), iValue);
         if(aResult.ec != std::errc{} || aResult.ptr != sv.data() + sv.size())
            throw std::runtime_error(std::string("Invalid ") + szName + ": " + std::string(sv));
         return iValue;
         };
      int const iPort = Parse(argv[2], "port");
      int const iLayers = Parse(argv[3], "gpu-layers");
      if(iPort < 1024 || iPort > 65535 || iLayers < 0 || iLayers > 999)
         throw std::runtime_error("Invalid port or GPU layers");
      ListDevices();
      auto aParams = llama_model_default_params();
      std::array<ggml_backend_dev_t, 2> arrDevices {};
      if(argc == 5) {
         if(iLayers == 0) throw std::runtime_error("Explicit GPU device requires positive gpu-layers");
         auto aDevice = ggml_backend_dev_by_name(argv[4]);
         if(!aDevice) throw std::runtime_error("Unknown device name");
         auto const aType = ggml_backend_dev_type(aDevice);
         if(aType != GGML_BACKEND_DEVICE_TYPE_GPU && aType != GGML_BACKEND_DEVICE_TYPE_IGPU)
            throw std::runtime_error("Selected device is not a GPU");
         arrDevices[0] = aDevice;
         aParams.devices = arrDevices.data();
         aParams.split_mode = LLAMA_SPLIT_MODE_NONE;
         aParams.main_gpu = 0;
         }
      std::cout << "Requested device: " << (iLayers == 0 ? "CPU (no layer offload)" :
         argc == 5 ? argv[4] : "automatic") << "; GPU layers: " << iLayers << std::endl;
      auto const aLoadStart = clock_ty::now();
      aParams.n_gpu_layers = iLayers;
      model_ptr pModel(llama_model_load_from_file(argv[1], aParams), llama_model_free);
      if(!pModel) throw std::runtime_error("Model loading failed");
      std::cout << "Model load seconds: " << Seconds(aLoadStart) << std::endl;
      auto aContextParams = llama_context_default_params();
      aContextParams.n_ctx = 4096;
      aContextParams.n_batch = 4096;
      auto const aContextStart = clock_ty::now();
      context_ptr pContext(llama_init_from_model(pModel.get(), aContextParams), llama_free);
      if(!pContext) throw std::runtime_error("Context creation failed");
      std::cout << "Context init seconds: " << Seconds(aContextStart) << std::endl;
      net::io_context theIO;
      net::ip::tcp::acceptor theAcceptor(theIO, {net::ip::make_address("127.0.0.1"),
         static_cast<unsigned short>(iPort)});
      std::cout << "Ready on 127.0.0.1:" << iPort << std::endl;
      for(;;) {
         try {
            beast::tcp_stream theStream(theIO);
            theAcceptor.accept(theStream.socket());
            beast::flat_buffer theBuffer;
            http::request_parser<http::string_body> theParser;
            theParser.body_limit(1048576);
            http::read(theStream, theBuffer, theParser);
            auto const& aRequest = theParser.get();
            std::cout << aRequest.method_string() << " " << aRequest.target() << std::endl;
            if(aRequest.method() == http::verb::post && aRequest.target() == "/v1/chat/stream") {
               auto const aInput = json::parse(aRequest.body());
               http::response<http::empty_body> aHeader{http::status::ok, aRequest.version()};
               aHeader.set(http::field::content_type, "text/event-stream");
               aHeader.set(http::field::cache_control, "no-cache");
               aHeader.keep_alive(false);
               aHeader.chunked(true);
               http::response_serializer<http::empty_body> aSerializer(aHeader);
               http::write_header(theStream, aSerializer);
               auto Emit = [&](std::string_view svEvent, json const& aData) {
                  auto const strEvent = "event: " + std::string(svEvent) + "\n" +
                     "data: " + aData.dump(-1, ' ', false, json::error_handler_t::replace) + "\n\n";
                  net::write(theStream, http::make_chunk(net::buffer(strEvent)));
                  };
               try {
                  std::size_t uSent = 0;
                  auto const aResult = Generate(pModel.get(), pContext, aInput,
                     [&](std::string const& strText) {
                        auto const strDelta = strText.substr(uSent);
                        try { (void)json(strDelta).dump(); }
                        catch(json::type_error const&) { return; }
                        Emit("delta", {{"content", strDelta}});
                        uSent = strText.size();
                        });
                  if(auto const& strText = aResult.at("content").get_ref<std::string const&>(); uSent < strText.size())
                     Emit("delta", {{"content", strText.substr(uSent)}});
                  Emit("done", aResult);
                  }
               catch(std::exception const& a) { Emit("error", {{"error", a.what()}}); }
               net::write(theStream, http::make_chunk_last());
               beast::error_code theError;
               theStream.socket().shutdown(net::ip::tcp::socket::shutdown_both, theError);
               continue;
               }
            http::response<http::string_body> aResponse{http::status::ok, aRequest.version()};
            aResponse.set(http::field::content_type, "application/json");
            aResponse.keep_alive(false);
            json aBody;
            try {
               if(aRequest.method() == http::verb::get && aRequest.target() == "/health")
                  aBody = {{"status", "ready"}};
               else if(aRequest.method() == http::verb::post && aRequest.target() == "/v1/chat")
                  aBody = Generate(pModel.get(), pContext, json::parse(aRequest.body()));
               else {
                  aResponse.result(http::status::not_found);
                  aBody = {{"error", "Unknown endpoint"}};
                  }
               }
            catch(std::exception const& a) {
               aResponse.result(http::status::bad_request);
               aBody = {{"error", a.what()}};
               }
            aResponse.body() = aBody.dump(-1, ' ', false, json::error_handler_t::replace);
            aResponse.prepare_payload();
            http::write(theStream, aResponse);
            std::cout << "HTTP response: " << aResponse.result_int() << std::endl;
            beast::error_code theError;
            theStream.socket().shutdown(net::ip::tcp::socket::shutdown_both, theError);
            }
         catch(std::exception const& a) { std::cerr << a.what() << '\n'; }
         }
      }
   catch(std::exception const& a) {
      std::cerr << a.what() << '\n';
      return 1;
      }
   }
