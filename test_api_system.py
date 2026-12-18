def test_health_reports_engine(app_client):
    r = app_client.get("/api/health").json()
    assert r["status"] == "ok" and r["engine"]["reachable"] and r["engine"]["version"] == "0.40.23"


def test_models_endpoint(app_client):
    r = app_client.get("/api/models")
    assert r.status_code == 200
    assert {m["name"] for m in r.json()["models"]} == {"qwen2.5-coder:7b", "nomic-embed-text:latest"}


def test_model_info_endpoint(app_client):
    r = app_client.get("/api/models/info", params={"name": "qwen2.5-coder:7b"}).json()
    assert r["context_length"] == 32768
    assert app_client.get("/api/models/info", params={"name": "x"}).status_code == 404


def test_set_default_model_validates(app_client):
    assert app_client.put("/api/models/default", json={"name": "nope"}).status_code == 404
    assert app_client.put("/api/models/default", json={"name": "qwen2.5-coder:7b"}).status_code == 200
    assert app_client.get("/api/models").json()["default_model"] == "qwen2.5-coder:7b"


def test_config_roundtrip_and_validation(app_client, tmp_data):
    r = app_client.put("/api/config", json={"generation": {"temperature": 0.3}})
    assert r.status_code == 200 and r.json()["generation"]["temperature"] == 0.3
    assert r.json()["generation"]["top_p"] == 0.9  # merged, not replaced
    assert (tmp_data / "config.json").exists()
    assert app_client.put("/api/config", json={"nonsense": {}}).status_code == 400
