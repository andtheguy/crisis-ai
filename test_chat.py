import asyncio
import json

import pytest
from fastapi.testclient import TestClient

from crisis_backend.engine import ChatChunk


def collect(ws, until="done", limit=200):
    out = []
    for _ in range(limit):
        m = json.loads(ws.receive_text())
        out.append(m)
        if m["type"] in (until, "error"):
            break
    return out


def set_default(c):
    assert c.put("/api/models/default", json={"name": "qwen2.5-coder:7b"}).status_code == 200


def test_chat_streams_and_persists(app_client, fake_ollama):
    set_default(app_client)
    with app_client.websocket_connect("/ws/chat") as ws:
        ws.send_text(json.dumps({"type": "chat", "conversation_id": None, "content": "Say hello please"}))
        events = collect(ws)
    kinds = [e["type"] for e in events]
    assert kinds[0] == "conversation" and kinds[1] == "start" and kinds[-1] == "done"
    assert "".join(e["text"] for e in events if e["type"] == "token") == "Hello, world!"
    cid = events[0]["conversation"]["id"]
    conv = app_client.get(f"/api/conversations/{cid}").json()
    assert conv["title"] == "Say hello please"
    assert [m["role"] for m in conv["messages"]] == ["user", "assistant"]
    assert conv["messages"][1]["content"] == "Hello, world!"
    assert conv["messages"][1]["stats"]["completion_tokens"] == 4
    # the system prompt was built from the persona and sent first
    sent = fake_ollama.requests[-1][2]["messages"]
    assert sent[0]["role"] == "system" and "Crisis AI" in sent[0]["content"]
    assert "Non-negotiable limits" in sent[0]["content"]


def test_followup_includes_history(app_client, fake_ollama):
    set_default(app_client)
    with app_client.websocket_connect("/ws/chat") as ws:
        ws.send_text(json.dumps({"type": "chat", "content": "first"}))
        cid = collect(ws)[0]["conversation"]["id"]
        ws.send_text(json.dumps({"type": "chat", "conversation_id": cid, "content": "second"}))
        collect(ws)
    sent = fake_ollama.requests[-1][2]["messages"]
    assert [m["role"] for m in sent] == ["system", "user", "assistant", "user"]
    assert sent[-1]["content"] == "second"


def test_regenerate_and_edit(app_client, fake_ollama):
    set_default(app_client)
    with app_client.websocket_connect("/ws/chat") as ws:
        ws.send_text(json.dumps({"type": "chat", "content": "original question"}))
        ev = collect(ws)
        cid = ev[0]["conversation"]["id"]
        user_id = ev[1]["user_message_id"]
        fake_ollama.chat_tokens = ["Second", " try"]
        ws.send_text(json.dumps({"type": "regenerate", "conversation_id": cid}))
        collect(ws)
        msgs = app_client.get(f"/api/conversations/{cid}").json()["messages"]
        assert [m["content"] for m in msgs] == ["original question", "Second try"]
        fake_ollama.chat_tokens = ["Edited", " answer"]
        ws.send_text(json.dumps({"type": "edit", "conversation_id": cid, "message_id": user_id,
                                 "content": "edited question"}))
        collect(ws)
    msgs = app_client.get(f"/api/conversations/{cid}").json()["messages"]
    assert [m["content"] for m in msgs] == ["edited question", "Edited answer"]


def test_errors_are_reported(app_client):
    with app_client.websocket_connect("/ws/chat") as ws:
        ws.send_text(json.dumps({"type": "chat", "content": "hi"}))  # no default model yet
        e = collect(ws)[-1]
        assert e["type"] == "error" and "No model" in e["message"]
        ws.send_text("not json")
        assert json.loads(ws.receive_text())["type"] == "error"
        ws.send_text(json.dumps({"type": "chat", "content": "hi", "model": "missing-model"}))
        assert collect(ws)[-1]["type"] == "error"


def test_search_rename_delete(app_client):
    set_default(app_client)
    with app_client.websocket_connect("/ws/chat") as ws:
        ws.send_text(json.dumps({"type": "chat", "content": "How do I write a WDM driver entry point?"}))
        cid = collect(ws)[0]["conversation"]["id"]
        ws.send_text(json.dumps({"type": "chat", "content": "Python asyncio tips"}))
        collect(ws)
    hits = app_client.get("/api/conversations", params={"q": "driver"}).json()["conversations"]
    assert [h["id"] for h in hits] == [cid]
    assert app_client.patch(f"/api/conversations/{cid}", json={"title": "Drivers"}).json()["title"] == "Drivers"
    assert app_client.delete(f"/api/conversations/{cid}").status_code == 200
    assert app_client.get(f"/api/conversations/{cid}").status_code == 404
    assert len(app_client.get("/api/conversations").json()["conversations"]) == 1


class SlowEngine:
    name = "slow"

    async def chat_stream(self, model, messages, options=None):
        for i in range(200):
            await asyncio.sleep(0.01)
            yield ChatChunk(text=f"t{i} ")
        yield ChatChunk(done=True)

    async def aclose(self):
        pass

    async def version(self):
        return "slow"


def test_stop_saves_partial_answer(tmp_data):
    from crisis_backend.api.app import create_app
    from crisis_backend.config import ConfigStore
    cfg = ConfigStore(path=tmp_data / "config.json")
    cfg.update({"engine": {"default_model": "any"}})
    with TestClient(create_app(cfg, SlowEngine())) as c:
        with c.websocket_connect("/ws/chat") as ws:
            ws.send_text(json.dumps({"type": "chat", "content": "long please"}))
            got = 0
            while got < 5:
                if json.loads(ws.receive_text())["type"] == "token":
                    got += 1
            ws.send_text(json.dumps({"type": "stop"}))
            ev = collect(ws)
            done = ev[-1]
            assert done["type"] == "done" and done["stopped"] is True
        cid = done["conversation_id"]
        msg = c.get(f"/api/conversations/{cid}").json()["messages"][-1]
    assert msg["stopped"] is True and 0 < msg["content"].count("t") < 200
