import argparse
import base64
import hashlib
import http.server
import json
import pathlib
import subprocess
import tempfile
import threading
import time

CLI_SHA256 = "b197d32aa7d1ed1742ce61ea5159f9e98f7a7220d2f8872141b4786a979f59a3"
IMG = base64.b64decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMB/axTMWYAAAAASUVORK5CYII=")
COL = {"id": "local", "url": "https://storage.to/c/offline-fixture", "expires_at": "2027-01-01T00:00:00Z"}

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("cli", type=pathlib.Path, help="Pinned official storageto.exe v0.5.0")
    parser.add_argument("--evidence", type=pathlib.Path, help="Optional synthetic output JSON")
    args = parser.parse_args()
    cli = args.cli.resolve()
    assert hashlib.sha256(cli.read_bytes()).hexdigest() == CLI_SHA256, "CLI digest mismatch"
    with tempfile.TemporaryDirectory(prefix="QuickShareCN-offline-") as td:
        directory = pathlib.Path(td)
        files = [directory / f"fixture {n+1:02}.png" for n in range(9)]
        for f in files:
            f.write_bytes(IMG)
        results = {}
        for case in ("full", "partial", "init", "settings", "finalize"):
            outputs = exercise(cli, files, case)
            results[case] = dict(status=outputs.returncode, stdout=outputs.stdout, stderr=outputs.stderr)
            print(f"{case}: PASS")
        if args.evidence:
            args.evidence.write_text(json.dumps(results, ensure_ascii=False, indent=2), encoding="utf-8")

def exercise(cli, files, case):
    entries = {}
    confirmations = []
    puts = []
    storage = {"created": 0, "deleted": 0, "expiration": 0, "ready": 0}
    guard = threading.Lock()

    class Handler(http.server.BaseHTTPRequestHandler):
        def reply(self, data, status=200):
            body = json.dumps(data).encode()
            self.send_response(status)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *args):
            pass

        def body(self):
            return self.rfile.read(int(self.headers.get("Content-Length", 0)))

        def fail(self, code):
            self.reply({"success": False, "error": f"offline fixture (HTTP {code})"}, code)

        def do_PUT(self):
            path, payload = self.path, self.body()
            if not path.startswith("/put/") or payload != IMG:
                self.fail(400)
                return
            with guard:
                puts.append(int(path.removeprefix("/put/")))
            time.sleep(0.07)
            self.reply({})

        def do_POST(self):
            payload = json.loads(self.body() or b"{}")
            path = self.path
            if path == "/api/collection":
                assert payload["expected_file_count"] == 9
                storage["created"] += 1
                self.reply({"success": True, "collection": COL, "owner_token": "offline-fixture-owner"})
            elif path == "/api/upload/init-batch":
                if case == "init":
                    self.fail(429)
                    return
                for n, item in enumerate(payload["files"]):
                    assert (item["filename"], item["content_type"], item["size"]) == (files[n].name, "image/png", len(IMG))
                    if case == "partial" and n == 3:
                        entries[str(n)] = {"success": False, "error": "rejected by offline fixture"}
                    else:
                        entries[str(n)] = {"success": True, "type": "single",
                            "upload_url": f"{server_url}/put/{n}", "r2_key": str(n)}
                self.reply({"success": True, "results": entries})
            elif path == "/api/upload/confirm-batch":
                assert payload["collection_id"] == "local"
                assert payload["expiry_days"] == 1
                confirmations.extend(int(item["r2_key"]) for item in payload["files"])
                self.reply({"success": True, "results": {str(n): {"success": True, "file": {"id": item["r2_key"]}}
                            for n, item in enumerate(payload["files"])}})
            elif path == "/api/collection/local/expiry":
                assert payload["days"] == 1
                storage["expiration"] += 1
                if case == "settings":
                    self.fail(403)
                    return
                self.reply({"success": True})
            elif path == "/api/collection/local/ready":
                storage["ready"] += 1
                if case == "finalize":
                    self.fail(503)
                    return
                self.reply({"success": True, "collection": COL})
            else:
                raise AssertionError(path)

        def do_DELETE(self):
            assert self.path == "/api/collection/local"
            assert self.headers["X-Owner-Token"] == "offline-fixture-owner"
            storage["deleted"] += 1
            self.reply({"success": True})

    with http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler) as httpd:
        server_url = f"http://127.0.0.1:{httpd.server_address[1]}"
        worker = threading.Thread(target=httpd.serve_forever, daemon=True)
        worker.start()
        try:
            out = subprocess.run([str(cli), "upload", "--api", server_url, "--json", "--no-token",
                "--expire", "1d", "--", *(str(f) for f in files)], capture_output=True,
                encoding="utf-8", errors="replace", timeout=12, check=False)
        finally:
            httpd.shutdown()
            worker.join()
    assert storage["created"] == 1
    if case == "init":
        assert out.returncode != 0 and "failed to init batch" in out.stderr and "429" in out.stderr
        assert not puts and not confirmations
    else:
        expected = set(range(9)) - ({3} if case == "partial" else set())
        assert len(puts) == len(expected) and set(puts) == expected, (case, puts)
        assert len(confirmations) == len(expected) and set(confirmations) == expected, (case, confirmations)
        assert f"Uploaded {len(expected)}/9 files" in out.stdout
        assert f"Confirming {len(expected)} files" in out.stdout
    if case in ("full", "partial"):
        offset = out.stdout.find("\n{")
        record = json.loads(out.stdout[offset+1:])
        assert record["is_collection"] and record["collection"]["url"] == COL["url"]
        if case == "full":
            assert out.returncode == 0 and not record.get("failed")
        else:
            assert out.returncode != 0 and len(record["failed"]) == 1
            assert record["failed"][0]["filename"] == files[3].name
    if case == "settings":
        assert out.returncode != 0 and "upload removed" in out.stderr
        assert storage["deleted"] == 1 and storage["ready"] == 0
    if case == "finalize":
        assert out.returncode != 0 and "failed to finalize collection" in out.stderr
        assert storage["ready"] == 1
    return out

if __name__ == "__main__":
    main()
