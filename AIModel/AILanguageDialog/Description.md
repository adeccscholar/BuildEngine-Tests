# AI Language Dialog

Native VCL/DFM C++23 client using libcurl and JSON. Sends arbitrary text and system prompts to a loopback AILanguageService, retains successful turns locally, displays metrics, and runs HTTP on a worker thread. Clear resets history. Current implementation uses the complete JSON response, not SSE; no server-side cancellation. Closing requests cancellation of the HTTP transfer, not inference. Native qualification pending.
