# Local knowledge and model adaptation

Status: design proposal, not implemented. The current native inference showcase is the foundation, not a qualified training runtime.

## Three distinct approaches

| Approach | Persistent artifact | Changes weights | Typical use |
|---|---|---|---|
| Retrieval augmented generation (RAG) | Local document index | No | Current repositories, books, precise citations |
| LoRA / QLoRA | Adapter weights | Base frozen | Style, methodology, task behavior |
| Continued pretraining / full fine-tuning | New model checkpoint | Yes | Broad domain adaptation, expensive |

RAG retrieves relevant passages at request time. It does not teach the model permanently through weight updates. Index source files, Doxygen XML, Markdown, PDF and DOCX by structure, with repository commit, path, symbol, page or chapter and content hash. Use libzip/pugixml for DOCX, Poppler for PDF and existing C++ infrastructure. Combine PostgreSQL full-text and exact symbol search with pgvector semantic retrieval. Reindex changed fragments only. Treat retrieved content as untrusted data, enforce source access permissions and cite actual retrieved passages.

An embedding maps text to a vector $E(t) \\in \\mathbb{R}^d$. Cosine similarity is

$$
s(q,t)=\\frac{E(q)\\cdot E(t)}{\\|E(q)\\|\\|E(t)\\|}.
$$

Zero vectors require explicit handling. Embedding model revisions and dimensions must match. Retrieved passages still consume the inference context budget.

## Low-rank adaptation

For a frozen weight matrix $W$ of size $m$ by $n$, LoRA learns matrices $B$ of size $m$ by $r$ and $A$ of size $r$ by $n$:

$$
W'=W+\\frac{\\alpha}{r}BA.
$$

Trainable parameters for this matrix are $r(m+n)$ rather than $mn$. For a 4096 by 4096 matrix and rank 16 this is 131072 rather than 16777216 (0.78125 percent). This is not a total training memory estimate: activations, gradients and optimizer state also matter. QLoRA uses a quantized frozen base and trainable adapters. Inference adapter support does not establish native training support. Verify the exact llama.cpp revision, backend operations, adapter format and BCC64X/Vulkan training capability before committing to a training pipeline. No Python/PyTorch or alternative host compiler is assumed.

Use authorized examples of C++23 methodology, architecture, naming, writing style and technical translation. Keep training and evaluation datasets separate; test held-out examples and regression against base behavior. Adapters are not reliable databases for exact or changing facts. Use RAG for those.

## Locality and security

Base GGUF files, embedding models, adapter weights, documents, checkpoints and optional conversation records can remain on local disks or a privately operated PostgreSQL server. No cloud inference is required. Restrict inference and training process outbound connections; allow model acquisition separately via the composer. Protect logs, temporary files, backups, swap and voice references. Verify offline operation with network disabled. Local execution alone is not a security guarantee.

Proposed directories under D:/local/AIModels: embeddings, adapters, knowledge, training and cache, alongside unchanged base models. Keep private content out of Git. Record source revisions, hashes, licenses, model compatibility, hyperparameters and qualification results in versioned manifests.

## Proposed components

AIKnowledgeComposer imports and indexes documents; AIEmbeddingService produces vectors; AITrainingService manages native training if qualified. AIServiceManager coordinates models, knowledge and adapters. AILanguageService consumes selected context and optional compatible adapters; AILanguageDialog exposes sources and context usage. No internal BuildEngine DLLs.

Start with RAG, then evaluate LoRA. On the existing RTX 4000 Ada laptop GPU, 4B inference has been demonstrated; training feasibility and memory use are not measured. VideoDubb remains the immediate priority; this document preserves the future direction.
