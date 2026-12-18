"""Live checks for phases >= 3, run by live_check.py against a real backend + Ollama."""
from __future__ import annotations

import asyncio
import json
import time

import websockets

WS = "ws://127.0.0.1:8799/ws/chat"


async def _ws_run(requests, stop_after_tokens=None, timeout=600):
    """Send a sequence of requests on one socket; return events per request."""
    results = []
    async with websockets.connect(WS, max_size=None) as ws:
        for req in requests:
            if callable(req):
                req = req(results)
            await ws.send(json.dumps(req))
            evs, tokens, t0 = [], 0, time.time()
            while True:
                ev = json.loads(await asyncio.wait_for(ws.recv(), timeout))
                evs.append(ev)
                if ev["type"] == "token":
                    tokens += 1
                    if stop_after_tokens and tokens == stop_after_tokens:
                        await ws.send(json.dumps({"type": "stop"}))
                if ev["type"] in ("done", "error"):
                    break
            evs.append({"type": "_elapsed", "s": round(time.time() - t0, 2)})
            results.append(evs)
    return results


def _text(evs):
    return "".join(e.get("text", "") for e in evs if e["type"] == "token")


def _done(evs):
    return next(e for e in evs if e["type"] in ("done", "error"))


def phase3(c, check):
    st = {}

    def stream_chat():
        res = asyncio.run(_ws_run([{"type": "chat", "conversation_id": None,
                                    "content": "My project is called Crisis AI and my favourite language is C++. "
                                               "Acknowledge in one short sentence.",
                                    "options": {"temperature": 0}}]))
        evs = res[0]
        d = _done(evs)
        assert d["type"] == "done", d
        tokens = [e for e in evs if e["type"] == "token"]
        assert len(tokens) > 3, "answer was not streamed in multiple chunks"
        st["cid"] = evs[0]["conversation"]["id"]
        return {"chunks": len(tokens), "answer": _text(evs)[:200], "tok_s": d["stats"].get("tokens_per_s"),
                "elapsed_s": evs[-1]["s"]}
    check("chat: real streamed answer over WebSocket", stream_chat)

    def context():
        res = asyncio.run(_ws_run([{"type": "chat", "conversation_id": st["cid"],
                                    "content": "What is my favourite language and what is my project called? "
                                               "Answer in under 15 words.", "options": {"temperature": 0}}]))
        ans = _text(res[0])
        assert "C++" in ans and "Crisis" in ans, ans
        return ans
    check("chat: multi-turn session keeps context", context)

    def stop():
        res = asyncio.run(_ws_run([{"type": "chat", "conversation_id": st["cid"],
                                    "content": "Write a 600-word essay on memory management in C++."}],
                                  stop_after_tokens=15))
        d = _done(res[0])
        assert d["type"] == "done" and d["stopped"], d
        msgs = c.get(f"/api/conversations/{st['cid']}").json()["messages"]
        assert msgs[-1]["stopped"] and len(msgs[-1]["content"]) < 400
        return {"saved_partial_chars": len(msgs[-1]["content"]), "elapsed_s": res[0][-1]["s"]}
    check("chat: stop generation mid-stream (partial answer saved)", stop)

    def regen():
        before = c.get(f"/api/conversations/{st['cid']}").json()["messages"]
        res = asyncio.run(_ws_run([{"type": "regenerate", "conversation_id": st["cid"],
                                    "options": {"num_predict": 40}}]))
        d = _done(res[0])
        assert d["type"] == "done", d
        after = c.get(f"/api/conversations/{st['cid']}").json()["messages"]
        assert len(after) == len(before) and after[-1]["id"] != before[-1]["id"]
        return {"messages": len(after), "new_answer_start": after[-1]["content"][:80]}
    check("chat: regenerate replaces the last answer", regen)

    def edit():
        msgs = c.get(f"/api/conversations/{st['cid']}").json()["messages"]
        first_user = msgs[0]["id"]
        res = asyncio.run(_ws_run([{"type": "edit", "conversation_id": st["cid"], "message_id": first_user,
                                    "content": "Reply with exactly: EDIT_OK", "options": {"temperature": 0}}]))
        after = c.get(f"/api/conversations/{st['cid']}").json()["messages"]
        assert len(after) == 2 and "EDIT_OK" in after[1]["content"], after
        return _text(res[0])
    check("chat: edit earlier message truncates and re-answers", edit)

    def code():
        res = asyncio.run(_ws_run([{"type": "chat", "conversation_id": None,
                                    "content": "Write a C++ function `int add(int a, int b)` in a fenced code block. No explanation.",
                                    "options": {"temperature": 0, "num_predict": 120}}]))
        ans = _text(res[0])
        assert "```" in ans and "int add" in ans, ans
        c.delete(f"/api/conversations/{res[0][0]['conversation']['id']}")
        return ans[:200]
    check("chat: programming answer with fenced code", code)


PHASES = {3: [phase3]}
