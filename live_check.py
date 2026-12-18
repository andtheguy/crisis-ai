"""Live end-to-end check against a REAL Ollama. Starts the backend on a real port in a thread,
calls it over HTTP, and asks the real model to answer. Writes a report and exits non-zero on failure.

Usage: python tests/live_check.py [--phase N] [--report path]"""
from __future__ import annotations

import argparse
import asyncio
import json
import os
import sys
import tempfile
import threading
import time
import traceback
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
# Isolated data dir so live tests never touch the user's real conversations or settings.
os.environ["CRISIS_DATA_DIR"] = tempfile.mkdtemp(prefix="crisis_live_")

import httpx  # noqa: E402
import uvicorn  # noqa: E402

from crisis_backend.api.app import create_app  # noqa: E402
from crisis_backend.config import ConfigStore  # noqa: E402
from crisis_backend.logging_setup import setup_logging  # noqa: E402

PORT = 8799
BASE = f"http://127.0.0.1:{PORT}"
results: list[dict] = []


def check(name: str, fn):
    t0 = time.time()
    try:
        detail = fn()
        results.append({"check": name, "ok": True, "ms": round((time.time() - t0) * 1000), "detail": detail})
    except Exception as e:  # noqa: BLE001 - record every failure
        results.append({"check": name, "ok": False, "ms": round((time.time() - t0) * 1000),
                        "detail": f"{type(e).__name__}: {e}", "trace": traceback.format_exc()[-1500:]})


def start_server(cfg: ConfigStore) -> uvicorn.Server:
    server = uvicorn.Server(uvicorn.Config(create_app(cfg), host="127.0.0.1", port=PORT, log_level="warning"))
    threading.Thread(target=server.run, daemon=True).start()
    for _ in range(100):
        if server.started:
            return server
        time.sleep(0.1)
    raise RuntimeError("backend did not start")


def pick_chat_model(models: list[dict]) -> str:
    for m in models:
        if "embed" not in m["name"]:
            return m["name"]
    raise RuntimeError("no chat model installed")


def phase2(c: httpx.Client):
    state = {}

    def health():
        r = c.get("/api/health").json()
        assert r["engine"]["reachable"], r
        return f"ollama {r['engine']['version']}"
    check("health: backend up and Ollama reachable", health)

    def models():
        r = c.get("/api/models")
        r.raise_for_status()
        ms = r.json()["models"]
        assert ms, "no models installed"
        state["models"] = ms
        return [f"{m['name']} ({m['size_bytes'] / 1e9:.2f} GB, {m['parameter_size']}, {m['quantization']})" for m in ms]
    check("models: detect installed models", models)

    def info():
        name = pick_chat_model(state["models"])
        state["chat_model"] = name
        r = c.get("/api/models/info", params={"name": name}).json()
        assert r["context_length"], r
        return {"model": name, "context_length": r["context_length"], "capabilities": r["capabilities"]}
    check("models: read capabilities + context length", info)

    def embed_caps():
        embeds = [m["name"] for m in state["models"] if "embed" in m["name"]]
        if not embeds:
            return "no embedding model installed (skipped)"
        r = c.get("/api/models/info", params={"name": embeds[0]}).json()
        assert "embedding" in r["capabilities"], r["capabilities"]
        return {"model": embeds[0], "capabilities": r["capabilities"]}
    check("models: embedding model reports 'embedding' capability", embed_caps)

    def default():
        r = c.put("/api/models/default", json={"name": state["chat_model"]})
        r.raise_for_status()
        return r.json()
    check("models: set default model", default)

    def respond():
        from crisis_backend.engine import create_engine

        async def go():
            eng = create_engine(ConfigStore().get())
            text, stats, first = "", {}, None
            t0 = time.time()
            async for ch in eng.chat_stream(state["chat_model"], [
                    {"role": "system", "content": "You are a test probe. Follow instructions exactly."},
                    {"role": "user", "content": "Reply with exactly the word CRISIS_OK and nothing else."}],
                    {"temperature": 0, "num_predict": 20}):
                if ch.text and first is None:
                    first = time.time() - t0
                text += ch.text
                if ch.done:
                    stats = ch.stats
            await eng.aclose()
            return text, stats, first
        text, stats, first = asyncio.run(go())
        assert "CRISIS_OK" in text, f"unexpected answer: {text!r}"
        return {"answer": text.strip(), "first_token_s": round(first or 0, 2), **stats}
    check("engine: real model answers a prompt (streamed)", respond)

    def running():
        return c.get("/api/models/running").json()
    check("models: running-model report (RAM/VRAM)", running)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--phase", type=int, default=2)
    ap.add_argument("--report", default=str(Path(__file__).resolve().parents[2] / "tools" / "live_report.txt"))
    args = ap.parse_args()
    setup_logging("info")
    cfg = ConfigStore()
    server = start_server(cfg)
    with httpx.Client(base_url=BASE, timeout=600) as c:
        phases = {2: [phase2]}
        try:
            import live_phases  # later phases register more checks here
            phases.update(live_phases.PHASES)
        except ImportError:
            pass
        for p in sorted(phases):
            if p <= args.phase:
                for fn in phases[p]:
                    fn(c) if fn is phase2 else fn(c, check)
    server.should_exit = True
    ok = all(r["ok"] for r in results)
    lines = [f"LIVE CHECK phase<={args.phase}: {'PASS' if ok else 'FAIL'}  ({sum(r['ok'] for r in results)}/{len(results)})"]
    for r in results:
        lines.append(f"[{'PASS' if r['ok'] else 'FAIL'}] {r['check']} ({r['ms']} ms)")
        lines.append("    " + json.dumps(r["detail"], ensure_ascii=False)[:1500])
        if not r["ok"]:
            lines.append(r.get("trace", ""))
    Path(args.report).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
