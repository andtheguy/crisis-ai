"""Test fixtures. `fake_ollama` is an httpx MockTransport that speaks Ollama's wire protocol,
used only to unit-test request/response handling; live tests (test_live_*.py) hit a real Ollama."""
from __future__ import annotations

import json
import os
import sys
from pathlib import Path

import httpx
import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))


class FakeOllama:
    def __init__(self):
        self.models = {"qwen2.5-coder:7b": 4_683_087_332, "nomic-embed-text:latest": 274_302_450}
        self.requests: list[tuple[str, str, dict]] = []
        self.chat_tokens = ["Hello", ", ", "world", "!"]

    def handler(self, request: httpx.Request) -> httpx.Response:
        body = json.loads(request.content) if request.content else {}
        self.requests.append((request.method, request.url.path, body))
        p = request.url.path
        if p == "/api/version":
            return httpx.Response(200, json={"version": "0.40.23"})
        if p == "/api/tags":
            return httpx.Response(200, json={"models": [
                {"name": n, "model": n, "size": s, "modified_at": "2026-12-18T23:00:00Z",
                 "details": {"family": "qwen2", "parameter_size": "7.6B", "quantization_level": "Q4_K_M"}}
                for n, s in self.models.items()]})
        if p == "/api/show":
            if body.get("model") not in self.models:
                return httpx.Response(404, json={"error": f"model '{body.get('model')}' not found"})
            return httpx.Response(200, json={
                "details": {"family": "qwen2", "parameter_size": "7.6B", "quantization_level": "Q4_K_M", "format": "gguf"},
                "model_info": {"general.architecture": "qwen2", "qwen2.context_length": 32768},
                "capabilities": ["completion", "tools", "insert"], "parameters": "stop <|im_end|>"})
        if p == "/api/ps":
            return httpx.Response(200, json={"models": []})
        if p == "/api/chat":
            if body.get("model") not in self.models:
                return httpx.Response(404, json={"error": "model not found, try pulling it first"})
            lines = [json.dumps({"message": {"role": "assistant", "content": t}, "done": False})
                     for t in self.chat_tokens]
            lines.append(json.dumps({"message": {"role": "assistant", "content": ""}, "done": True,
                                     "done_reason": "stop", "prompt_eval_count": 12, "eval_count": 4,
                                     "eval_duration": 400_000_000, "total_duration": 900_000_000}))
            return httpx.Response(200, content="\n".join(lines).encode())
        if p == "/api/embed":
            return httpx.Response(200, json={"embeddings": [[float(len(t)), 1.0, 0.5] for t in body["input"]]})
        if p == "/api/pull":
            lines = [json.dumps({"status": "pulling manifest"}),
                     json.dumps({"status": "downloading", "total": 100, "completed": 50, "digest": "sha256:x"}),
                     json.dumps({"status": "success"})]
            self.models[body["model"]] = 100
            return httpx.Response(200, content="\n".join(lines).encode())
        if p == "/api/delete":
            if body.get("model") not in self.models:
                return httpx.Response(404, json={"error": "model not found"})
            del self.models[body["model"]]
            return httpx.Response(200)
        return httpx.Response(404, json={"error": "unknown endpoint"})


@pytest.fixture
def fake_ollama():
    return FakeOllama()


@pytest.fixture
def tmp_data(tmp_path, monkeypatch):
    monkeypatch.setenv("CRISIS_DATA_DIR", str(tmp_path))
    return tmp_path


@pytest.fixture
def app_client(fake_ollama, tmp_data):
    from fastapi.testclient import TestClient
    from crisis_backend.api.app import create_app
    from crisis_backend.config import ConfigStore
    from crisis_backend.engine import OllamaEngine
    cfg = ConfigStore(path=tmp_data / "config.json")
    eng = OllamaEngine(transport=httpx.MockTransport(fake_ollama.handler))
    with TestClient(create_app(cfg, eng)) as c:
        yield c
