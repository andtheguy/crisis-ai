import asyncio

import httpx
import pytest

from crisis_backend.engine import EngineError, OllamaEngine
from crisis_backend.engine.ollama import clean_options


def run(coro):
    return asyncio.run(coro)


def make(fake):
    return OllamaEngine(transport=httpx.MockTransport(fake.handler))


def test_list_models_parses_details(fake_ollama):
    models = run(make(fake_ollama).list_models())
    assert [m.name for m in models] == ["nomic-embed-text:latest", "qwen2.5-coder:7b"]
    q = models[1]
    assert q.size_bytes == 4_683_087_332 and q.parameter_size == "7.6B" and q.quantization == "Q4_K_M"


def test_model_info_reads_context_and_capabilities(fake_ollama):
    info = run(make(fake_ollama).model_info("qwen2.5-coder:7b"))
    assert info.context_length == 32768
    assert "completion" in info.capabilities and "vision" not in info.capabilities
    assert info.size_bytes == 4_683_087_332


def test_model_info_missing_model_raises_404(fake_ollama):
    with pytest.raises(EngineError) as e:
        run(make(fake_ollama).model_info("nope"))
    assert e.value.status == 404


def test_chat_stream_yields_tokens_then_stats(fake_ollama):
    async def go():
        out = []
        async for c in make(fake_ollama).chat_stream("qwen2.5-coder:7b", [{"role": "user", "content": "hi"}],
                                                    {"temperature": 0.2, "bogus": 1, "seed": None}):
            out.append(c)
        return out
    chunks = run(go())
    assert "".join(c.text for c in chunks) == "Hello, world!"
    assert chunks[-1].done and chunks[-1].stats["completion_tokens"] == 4
    assert chunks[-1].stats["tokens_per_s"] == 10.0
    sent = fake_ollama.requests[-1][2]
    assert sent["options"] == {"temperature": 0.2}  # unknown + None options dropped
    assert sent["stream"] is True


def test_chat_unknown_model_error(fake_ollama):
    async def go():
        async for _ in make(fake_ollama).chat_stream("missing", [{"role": "user", "content": "x"}]):
            pass
    with pytest.raises(EngineError) as e:
        run(go())
    assert "pulling" in str(e.value)


def test_unreachable_engine_gives_503():
    eng = OllamaEngine("http://127.0.0.1:9")  # nothing listens on port 9
    with pytest.raises(EngineError) as e:
        run(eng.version())
    assert e.value.status == 503


def test_embed_and_pull_and_delete(fake_ollama):
    eng = make(fake_ollama)
    assert run(eng.embed("nomic-embed-text", ["ab", "abcd"])) == [[2.0, 1.0, 0.5], [4.0, 1.0, 0.5]]

    async def pull():
        return [p async for p in eng.pull("llama3.2:3b")]
    events = run(pull())
    assert events[-1]["status"] == "success" and events[1]["completed"] == 50
    run(eng.delete("llama3.2:3b"))
    assert "llama3.2:3b" not in fake_ollama.models


def test_clean_options():
    assert clean_options({"temperature": 0.5, "num_ctx": 4096, "evil": "x", "top_k": None}) == \
        {"temperature": 0.5, "num_ctx": 4096}
