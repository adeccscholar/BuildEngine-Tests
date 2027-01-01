#include "VoiceSession.h"
#include <iostream>
#include <algorithm>
#include <bit>
using namespace adecc::voice;

void WriteWave(std::filesystem::path const& aPath,std::span<float const> aSamples) {
   if(aSamples.size()>(UINT32_MAX-36u)/2u) throw std::runtime_error("WAV too large");
   if(std::filesystem::exists(aPath)) throw std::runtime_error("Output already exists");
   auto aTemp=aPath; aTemp += ".partial";
   std::ofstream aOut(aTemp,std::ios::binary|std::ios::trunc);
   auto Write=[&](auto a){ aOut.write(reinterpret_cast<char const*>(&a),sizeof(a)); };
   static_assert(std::endian::native==std::endian::little);
   auto const uBytes=static_cast<uint32_t>(aSamples.size()*2);
   aOut.write("RIFF",4); Write(uint32_t{36}+uBytes); aOut.write("WAVEfmt ",8);
   Write(uint32_t{16}); Write(uint16_t{1}); Write(uint16_t{1}); Write(uint32_t{24000});
   Write(uint32_t{48000}); Write(uint16_t{2}); Write(uint16_t{16});
   aOut.write("data",4); Write(uBytes);
   for(float fl:aSamples) {
      if(!std::isfinite(fl)) throw std::runtime_error("Non-finite audio sample");
      Write(static_cast<int16_t>(std::lround(std::clamp(fl,-1.0f,1.0f)*32767.0f)));
      }
   aOut.close();
   if(!aOut) throw std::runtime_error("WAV write failed");
   std::filesystem::rename(aTemp,aPath);
   }

int main(int argc,char** argv) {
   try {
      if(argc!=4) {
         std::cerr<<"Usage: AIVoiceService talker.gguf codec.gguf device\n";
         return 2;
         }
      VoiceSession aSession(argv[1],argv[2],argv[3]);
      std::cout<<"Ready: "<<aSession.ModelType()<<" | "<<qt_version()<<'\n';
      for(auto const& str:aSession.Speakers()) std::cout<<"Speaker: "<<str<<'\n';
      std::cout<<"Enter output path, language, speaker, instruction, text on five separate lines; EOF exits.\n";
      std::string strPath,strLanguage,strSpeaker,strInstruction,strText;
      while(std::getline(std::cin,strPath)) {
         if(!std::getline(std::cin,strLanguage)||!std::getline(std::cin,strSpeaker)||
            !std::getline(std::cin,strInstruction)||!std::getline(std::cin,strText)) throw std::runtime_error("Incomplete request");
         try {
            auto vec=aSession.Synthesize(strText,strLanguage,strSpeaker,strInstruction);
            WriteWave(strPath,vec);
            std::cout<<"PASS: "<<vec.size()<<" samples\n";
            }
         catch(std::exception const& aError) { std::cerr<<"Request failed: "<<aError.what()<<'\n'; }
         }
      return 0;
      }
   catch(std::exception const& aError) { std::cerr<<aError.what()<<'\n'; return 1; }
   }
