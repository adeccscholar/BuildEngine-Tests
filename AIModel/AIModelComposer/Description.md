# AIModelComposer

Native C++23 Win64x showcase. Uses the independent AIModels.xml and the existing model catalog. Explicit list, install and verify commands; pinned model revisions and SHA-256 integrity checks are preserved.

Native build and runtime deployment require qualification. No internal BuildEngine DLLs or headers are used.

Native libcurl HTTPS transfer and OpenSSL EVP SHA-256 replace internal DLL calls. TLS trust configuration follows the managed curl build.
