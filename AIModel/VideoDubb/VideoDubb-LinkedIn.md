# From a LinkedIn conversation to a native C++ AI production system

On December 30, 2026, I responded to an article by Ben Schwenk reaffirming the commitment to Delphi and C++Builder and discussing the need for batch-capable tooling to integrate AI more effectively.

I wanted to extend that argument in two directions. First, C++Builder already provides a route to automated builds through CMake. BuildEngine is our practical demonstration of how far this can be taken, integrating complex native libraries and their dependencies in a reproducible environment. Second, batch capability is not merely a requirement for AI agents. It is fundamental to professional software development, continuous integration and repeatable build and validation processes.

AI helped me participate in that international discussion, not by writing my argument for me, but by helping me structure my own thoughts clearly and translate them into English. Bjarne Stroustrup reacted again. That experience made me consider another language barrier: my technical videos.

I wanted to make those videos accessible to an international audience through accurate subtitles and alternative audio tracks, without losing the character of the original presentation. VideoDubb therefore has two equally important purposes: it is a showcase for C++Builder and the libraries provided by BuildEngine, and it addresses a real, recurring requirement in my own video production.

I wanted more than subtitles or a translated voice. In a technical presentation, a pause, a gesture towards a whiteboard and a change of camera can carry meaning. Preserving that relationship is a real engineering challenge.

So we started building VideoDubb in modern C++, using C++Builder. FFmpeg prepares and reconstructs media; whisper.cpp and Whisper large-v3-turbo recognize speech; llama.cpp and Qwen3 correct and translate it; qwentts.cpp and Qwen3-TTS provide a path towards local voice synthesis. ggml provides the computational foundation. Now OpenCV adds another dimension: visual motion analysis.

This is precisely the freedom BuildEngine was designed to provide. We can combine libraries through a consistent native build and dependency environment instead of rebuilding our architecture around each new requirement.

Python is an important language, but it is not a prerequisite for AI applications. C++ is already foundational to much of the underlying infrastructure. We can use local inference and openly available models directly in C++Builder, retaining control over data, quality, hardware and recurring costs.

Our goal is a repeatable production process for hundreds of videos: recognize speech in acoustically separated windows, reconstruct sentences, correct German without changing its rhythm, translate into natural English, synthesize speech and align it with the original performance. The output should include not only video, but also audio tracks, manuscripts, transcripts, subtitles and quality evidence.

We are also exploring reusable speaker references, independent evaluation and configurable camera compositions. The first OpenCV integration measures motion; reliable person tracking, semantic gesture alignment and continuous emotion transfer are still ahead of us. That distinction matters: an ambitious architecture is not the same as a qualified result.

For me, this is a much more interesting demonstration of AI than generating another piece of source code. AI becomes part of a real application, and the application becomes a continuously improving engineering process.

That is the freedom I wanted from BuildEngine.

#Cpp #CppBuilder #BuildEngine #LocalAI #OpenCV #SoftwareArchitecture
