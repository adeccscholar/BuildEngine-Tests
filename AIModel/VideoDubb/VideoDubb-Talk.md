# From a LinkedIn article to an audiovisual AI production system
## Volker Hillmann | adecc Scholar | January 2027

### 1. The conversation that started it
On December 30, 2026, I responded to an article by Ben Schwenk reaffirming the commitment to Delphi and C++Builder and discussing the need for batch-capable tooling to integrate AI more effectively.

I wanted to extend that argument in two directions. First, C++Builder already provides a route to automated builds through CMake. BuildEngine is our practical demonstration of how far this can be taken, integrating complex native libraries and their dependencies in a reproducible environment. Second, batch capability is not merely a requirement for AI agents. It is fundamental to professional software development, continuous integration and repeatable build and validation processes.

AI helped me participate in that international discussion, not by writing my argument for me, but by helping me structure my own thoughts clearly and translate them into English. Bjarne Stroustrup reacted again. That experience made me consider another language barrier: my technical videos.

### Knowledge sharing as a professional responsibility

For me, these live sessions are not a hobby. As software architects and experienced professionals, we have a responsibility towards students, learners and colleagues who want to continue their education. Everything we know has been built on the knowledge, experience and generosity of others. We stand on their shoulders, and I believe we have an obligation to pass that knowledge on.

Professional commercial training has its place, but access to foundational knowledge should not depend on the ability to pay for expensive courses. Knowledge should be freely accessible.

The COVID-19 pandemic gave me, as a business consultant, both additional time to pursue this commitment and a practical reason to develop our technical communication infrastructure. Software architecture emerges through discussion: sometimes with a pen and squared paper, sometimes on a napkin, sometimes in front of a flip chart. Remote collaboration needed to preserve that spontaneous, interactive way of working. We therefore needed sophisticated video production capabilities and interactive whiteboards, not merely video conferencing.

That infrastructure also became the foundation for our technical live sessions. VideoDubb is a continuation of the same commitment: using technology to remove barriers to learning and participation, this time across languages.

### Teaching is more than presenting slides

I have never been particularly fond of the conventional webinar format: a PowerPoint presentation being read aloud, accompanied by a small webcam image showing little more than the speaker's head. It may be convenient, but it does not reflect how I want to teach software development.

Programming is a creative and intellectual process. To explain it, I believe we need to write code live, explore alternatives, encounter problems, make mistakes and demonstrate how we arrive at a solution. A prepared presentation can support this process, but it cannot replace it.

Communication also involves the whole person. Body language, gestures, movement, facial expressions and pauses contribute to understanding. When I move between the podium, the development environment and the whiteboard, these changes serve a didactic purpose. They allow me to move between abstraction, discussion and concrete implementation.

This is why our video production environment uses different camera compositions rather than reducing the speaker to a talking head. It is also why translating our videos requires more than replacing an audio track. The translated explanation must remain connected to the visible actions, the live coding and the development of ideas. This creates a genuine engineering requirement for audiovisual analysis and synchronization, including the use of OpenCV.

### The value of the journey, including our mistakes

I consider mistakes an essential part of learning. Nobody should regard themselves as infallible or present themselves as such. In my live coding sessions, I want people to see not only successful solutions, but also the mistakes, doubts and corrections that lead to them.

This is one of my concerns about AI-generated solutions. A convincing answer can create the impression of understanding, even when the person receiving it cannot explain, evaluate or take responsibility for it. Even a correct answer can deprive us of a valuable learning experience if it replaces the process of discovery.

Consider reading a novel. A summary may tell us what happens, but it cannot replace the experience of reading it: the emotional journey, the development of tension, the uncertainty and the images created by our own imagination. Knowing the outcome is not the same as experiencing the story.

Something similar applies to software development. Receiving a finished solution is not the same as understanding a problem, exploring alternatives and discovering why a particular solution works.

If we allow AI to replace these intellectual and creative processes, we risk losing far more than jobs. We risk weakening our capacity for independent judgement, imagination and discovery.

This concern also connects VideoDubb to the ideas behind my book, *Die Antwort klingt richtig* (literally, *The Answer Sounds Right*). My aim is not to reject AI, but to use it in ways that extend human capabilities without surrendering the processes through which we learn, understand and create.

I host two live technical sessions every week on Twitch, combining live coding, lectures and discussions on modern C++, C and C++ university course topics, databases and general IT challenges. So far, Twitch accounts for 538 videos, more than 70,000 live viewers and more than 100,000 views including VOD, despite a retention period of just 15 days and our supposedly rather boring technical subjects. Across two YouTube channels, 262 videos have generated 45,000 views, most without advertising. These figures describe platform audiences and views, not necessarily distinct individuals or distinct recordings.

Until now, this work has largely been limited to a German-speaking audience. The scale of the existing material and the continuing production of new videos explain why I want a powerful, reusable production system rather than a collection of individual translations. My ambition is to make this knowledge accessible internationally.

I wanted to make those videos accessible to an international audience through accurate subtitles and alternative audio tracks, without losing the character of the original presentation. VideoDubb therefore has two equally important purposes: it is a showcase for C++Builder and the libraries provided by BuildEngine, and it addresses a real, recurring requirement in my own video production.

### The curiosity to build

When I was a young adult, my brothers used to tease me:

> “Volker would even do the laundry if he could program it!”

Looking back, they probably understood something fundamental about me. Whenever I encounter a problem, I wonder whether I could solve it using my own skills, knowledge and imagination. And if I have the means to solve it myself, why shouldn't I?

To me, C++, together with its enormous ecosystem of open-source libraries, is the ultimate Swiss Army knife of software development. It gives us the freedom to explore ideas, combine technologies and create things that did not exist before. But even the greatest tool remains a tool. What makes it powerful is human creativity, curiosity, aspiration and imagination, combined with the knowledge and experience required to use it.

### AI as an intellectual sparring partner

I do not see artificial intelligence merely as a tool for completing tasks or generating source code. I also see it as an intellectual sparring partner. Its ability to read and analyse large amounts of information quickly helps me explore alternative perspectives, challenge prevailing assumptions and examine the biases behind widely accepted opinions. I can test arguments, investigate sophisms and deliberately challenge the dialogue itself.

The value of these conversations is not necessarily agreement. Sometimes it lies in having to defend a position, reconsider an assumption or formulate an idea more precisely. Challenging conventional thinking does not mean that unconventional thinking is automatically correct.

AI itself is not free from bias. It can reproduce conventional assumptions, confuse plausibility with truth and present flawed reasoning with remarkable linguistic confidence. That is precisely why critical thinking remains indispensable.

**I do not want AI to think instead of me. I want it to challenge me to think further.**

Combined with the technological freedom offered by C++ and its open-source ecosystem, AI allows me to move between imagination, intellectual exploration and practical implementation. The human being remains the source of aspiration, curiosity, creativity and responsibility.

VideoDubb is a personal example of this philosophy. Rather than accepting a language barrier that limits my ability to share knowledge, I began exploring how to overcome it using the tools and knowledge available to me. And perhaps my brothers were right after all.

### 2. A real application, not another code generation demonstration
AI is not limited to writing text or source code. It can become a component of a real engineering system. Python is valuable, but it is not a prerequisite for AI applications. C++ is a foundational language in much of the infrastructure on which AI depends. Our application is native C++23, built with C++Builder and BCC64X on Windows Win64x, using dynamic libraries managed by BuildEngine. Local inference and openly available model weights give us control over data, repeatability, hardware utilization and operating costs; they do not make compute free or remove model licensing obligations.

Much of today's AI debate troubles me. Some dismiss AI altogether, while others exaggerate its capabilities and promote the idea of the replaceable programmer as a business model. Neither position captures what I consider its real potential. AI is fallible and cannot assume professional responsibility. Yet it can perform valuable tasks within systems designed, validated and maintained by people.

We should look beyond AI as a tool for generating source code. We need AI inside our applications, and we need better-qualified developers who understand its capabilities, limitations and integration, not fewer developers. VideoDubb is one example. Another direction we want to explore is recognizing Magic: The Gathering cards through computer vision and AI, combining visual recognition with structured card data.

As C++ developers, we are first-class passengers in this ecosystem: we can directly use and combine many of the open-source libraries that form the technological foundation of modern AI. This advantage is too often overlooked. BuildEngine makes that freedom tangible by providing a consistent native environment in which new capabilities can be composed into applications.

VideoDubb is also an expression of my own imagination and creativity. The ideas, the mistakes, the discoveries and the learning are part of my work as a human developer. AI supports that process; it does not replace my curiosity, judgement or responsibility.

### 3. The architecture
BuildEngine provides compatible library packages, dependencies and build contracts. FFmpeg decodes and prepares media, extracts PCM, resamples, synchronizes and muxes audio and video. whisper.cpp runs Whisper large-v3-turbo for speech recognition. llama.cpp runs Qwen3-4B Q4_K_M for bounded German corrections and English translation. ggml supplies tensor computation and CPU/Vulkan execution. qwentts.cpp runs Qwen3-TTS Base 0.6B Q8_0 and its 12 Hz tokenizer for voice references and synthesis. OpenCV core, imgproc and video add visual motion analysis. nlohmann-json provides structured records; pugixml handles configuration. The GPU target is the NVIDIA RTX 4000 Ada Laptop GPU, selected as Vulkan1 on our development system, with CPU execution where supported. The application controls resource use and preserves intermediate results.

### 4. From sound to language
First prepare the canonical video and audio timeline. Detect quiet intervals before recognition, partition audio into disjoint windows, then let Whisper generate timestamped tokens. Technical vocabulary prompts help recognition of C++Builder, Clang, BuildEngine and other terms. Reconstruct sentences across recognition boundaries, retaining token provenance. German correction must preserve word order and rhythm: repair recognition errors, remove meaningless hesitation sounds and restore punctuation, not rewrite the speaker. Speaker identification and speaker-turn segmentation are architectural goals, not yet qualified. Produce German manuscript, transcript and subtitles from the reconstructed material. Translate into idiomatic English while preserving meaning and eventually semantic timing anchors.

### Local knowledge and continuous improvement

My technical presentations are not isolated pieces of content. They are connected to years of work as an author, software architect and library developer. My book manuscripts, including *C++ neu denken*, *Die Struktur der Information* and my architecture manifesto, the adecc-core-lib libraries, BuildEngine's structured technical information and specialized projects such as CORBA integration using variadic templates and CMake scripts can form a local knowledge base.

This knowledge can help speech recognition anticipate specialized vocabulary, support contextual correction of German transcripts and improve the consistency of technical translations. It can also help distinguish project-specific terminology from superficially plausible but incorrect alternatives.

The aim is a continuous local improvement process: reviewed corrections, terminology, technical documentation and evaluation examples become reusable knowledge for future productions. Local retrieval and contextual prompting can improve results without changing model weights. Where appropriate, targeted model adaptation or fine-tuning can be evaluated separately, using curated examples and independent validation. Neither retrieval nor correction automatically trains a model.

This creates a connection between my books, libraries, projects and presentations while retaining control over unpublished material, model selection and quality. The architecture should distinguish verified knowledge from model-generated suggestions and preserve the original meaning of each presentation.

### 5. From language back to a performance
A technical presentation is more than speech. A hand pointing at a whiteboard, a pause before a conclusion and a change of camera all matter. FFmpeg and OpenCV now form the visual-analysis path: timestamped luminance changes and dense optical flow are initial observations, not qualified gesture or mouth recognition. Our configurable shot vocabulary covers standing at a podium, podium with detail, room-wide, seated close-up, seated inset with code, standing at a whiteboard and whiteboard with speaker inset. Backgrounds must not define speaker identity or shot semantics. Person tracking, semantic gestures and transition-aware alignment are the next steps.

### 6. Voice and expression
Record reusable MP4 references with Wirecast, using a shared JSON catalog and recording guide. Compare scripted takes against Whisper using word error rate. Extract Qwen embeddings from suitable German takes, form a cosine-medoid consensus and evaluate against held-out takes. The candidate is experimental and not automatically enrolled. English references evaluate cross-language pronunciation rather than teaching the model a German accent. Measure F0, energy, periodicity and pauses over time. Continuous expression transfer and exact audiovisual alignment remain research and engineering work. Obtain consent before using a person's voice.

### 6a. Synchronization as a mathematical optimization problem
We do not want to squeeze every English sentence into a rigid German time slot. We want to preserve the rhythm of a human presentation, including its pauses and visual transitions. The original video stays unchanged. We first construct a feasible speech schedule, then optimize placement against the original boundaries and visual scene candidates.

The synchronization stage first constructs a feasible ordered schedule with tempo factors 0.90–1.20, a maximum boundary drift of eight seconds and a 100 ms filter margin. With nominal boundaries s_i, e_i, planned speech duration q_i (budget minus margin), and placement x_i, the objective is Σ[(x_i−s_i)²+(x_i+q_i−e_i)²+2 C_i(x_i)], in seconds, where C_i counts scene candidates crossed by the displaced boundaries. Four alternating coordinate-descent passes test feasible positions on a 100 ms grid and additional boundary and midpoint candidates. Only strictly improving positions are accepted. Tempo and budgets remain fixed in this pass. The manifest records objective_before, objective_after and scene_anchor_count. Missing timestamp mapping reduces the objective to temporal displacement alone. This is a local planned-placement optimization, not measured lip synchronization. Natural pause matching, regional motion coupling, continuous gain, joint tempo/placement optimization, actual-output evaluation and configurable objective weights remain open.

This is also an example of why AI inside an application is not the same as AI generating an application. Classical mathematics, FFmpeg, OpenCV and neural speech models work together. No additional speaker or studio reference is required for this first optimization. The spatial motion grid and the 90 external terminology rules are configurable product features rather than hard-coded assumptions about my studio or vocabulary.

### 7. Production outputs and continuous improvement
The intended deliverables are the video with original and English tracks, separate English audio, German and English manuscripts and transcripts, SRT/VTT subtitles and machine-readable provenance and quality reports. Existing pipeline stages produce many of these; complete bilingual transcript parity and final quality qualification remain goals. Reuse validated stages by source and model identity, review errors, improve reusable vocabulary, test new models and maintain independent evaluation sets. Hundreds of videos require a continuous production process, not a one-off translation.

### 8. Closing
The important result is not that AI wrote some C++ code. It is that C++Builder, BuildEngine and open model runtimes allow us to compose a real application, learn from its failures and extend it when a new requirement appears. OpenCV is a concrete example: visual understanding becomes a new engineering dimension without abandoning the native architecture.

*Status: January 2, 2027. OpenCV spatial analysis and external terminology rules compiled successfully according to the author; synchronization revision 4 committed, native build and runtime qualification pending. Person recognition, semantic visual alignment, approved multi-reference enrollment and continuous emotion transfer are not completed. The LinkedIn interaction and audience statistics are the author's account, not independently verified.*
