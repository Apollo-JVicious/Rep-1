"""Localhost-only HTTP bridge inside Unreal Editor 5.6/5.8 for Antigravity MCP.

Starts an idempotent background ThreadingHTTPServer bound strictly to 127.0.0.1 and
marshals all ``unreal`` API calls onto the Editor Game Thread via
``unreal.register_slate_post_tick_callback``.
"""
from __future__ import annotations

import contextlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import io
import json
import os
import queue
import threading
import traceback
from typing import Any, Callable

import unreal

import ue_driver_suite as driver

DEFAULT_PORT = int(os.environ.get("AGY_UE_PORT", "47719"))

_SERVER: ThreadingHTTPServer | None = None
_SERVER_THREAD: threading.Thread | None = None
_TICK_HANDLE: Any = None
_TASK_QUEUE: queue.Queue[tuple[Callable[[], Any], threading.Event, dict[str, Any]]] = queue.Queue()
_LOCK = threading.Lock()


def _dispatch_on_game_thread(fn: Callable[[], Any], timeout_sec: float = 25.0) -> Any:
    done = threading.Event()
    box: dict[str, Any] = {}
    _TASK_QUEUE.put((fn, done, box))
    if not done.wait(timeout=timeout_sec):
        raise TimeoutError(
            f"Unreal Editor Game Thread did not process request within {timeout_sec:.1f}s "
            "(Editor may be modal-blocked, compiling shaders, or paused)."
        )
    if "error" in box:
        raise RuntimeError(box["error"])
    return box.get("result")


def _on_slate_post_tick(_delta_seconds: float) -> None:
    # Process bounded work per tick so Slate remains responsive.
    for _ in range(16):
        try:
            fn, done, box = _TASK_QUEUE.get_nowait()
        except queue.Empty:
            break
        try:
            box["result"] = fn()
        except Exception as exc:
            box["error"] = f"{type(exc).__name__}: {exc}\n{traceback.format_exc()}"
        finally:
            done.set()


def _execute_python(code: str) -> dict[str, Any]:
    buf_out = io.StringIO()
    buf_err = io.StringIO()
    ns: dict[str, Any] = {"unreal": unreal, "driver": driver, "__name__": "__antigravity_exec__"}
    with contextlib.redirect_stdout(buf_out), contextlib.redirect_stderr(buf_err):
        exec(compile(code, "<antigravity_ue_exec>", "exec"), ns, ns)
    return {
        "ok": True,
        "stdout": buf_out.getvalue(),
        "stderr": buf_err.getvalue(),
    }


def _health_payload() -> dict[str, Any]:
    proj_dir = ""
    saved_logs = ""
    engine_ver = ""
    try:
        proj_dir = unreal.Paths.project_dir()
        saved_logs = os.path.join(unreal.Paths.project_saved_dir(), "Logs")
        engine_ver = unreal.SystemLibrary.get_engine_version()
    except Exception:
        pass
    return {
        "ok": True,
        "bridge": "antigravity-unreal-eyes",
        "port": DEFAULT_PORT,
        "engine_version": engine_ver,
        "project_dir": proj_dir,
        "logs_dir": saved_logs,
        "is_editor": bool(getattr(unreal, "is_editor", lambda: True)()),
    }


class _BridgeHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, format: str, *args: Any) -> None:
        return  # Keep UE Output Log quiet unless an error occurs.

    def _send_json(self, status: int, payload: dict[str, Any]) -> None:
        raw = json.dumps(payload).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def _read_json(self) -> dict[str, Any]:
        length = int(self.headers.get("Content-Length", "0") or 0)
        if length <= 0:
            return {}
        body = self.rfile.read(length).decode("utf-8")
        return json.loads(body) if body.strip() else {}

    def do_GET(self) -> None:
        try:
            if self.path == "/health":
                res = _dispatch_on_game_thread(_health_payload, timeout_sec=10.0)
                self._send_json(200, res)
            else:
                self._send_json(404, {"ok": False, "error": f"Unknown endpoint: {self.path}"})
        except Exception as exc:
            self._send_json(500, {"ok": False, "error": str(exc)})

    def do_POST(self) -> None:
        try:
            data = self._read_json()
            if self.path == "/capture_viewport":
                res = _dispatch_on_game_thread(
                    lambda: driver.capture_viewport(
                        out_path=str(data.get("out_path", "")),
                        width=int(data.get("width", 1280)),
                        height=int(data.get("height", 720)),
                        camera_preset=str(data.get("camera_preset", "")),
                        target_actor=str(data.get("target_actor", "")),
                    )
                )
            elif self.path == "/console":
                res = _dispatch_on_game_thread(
                    lambda: driver.run_console_command(str(data.get("command", "")))
                )
            elif self.path == "/driver":
                res = _dispatch_on_game_thread(
                    lambda: driver.run_driver_command(
                        str(data.get("action", "")),
                        data.get("params") or {},
                    )
                )
            elif self.path == "/bounds":
                res = _dispatch_on_game_thread(
                    lambda: driver.check_scene_bounds(str(data.get("actor_filter", "")))
                )
            elif self.path == "/logs":
                res = _dispatch_on_game_thread(
                    lambda: driver.read_output_log(
                        tail_lines=int(data.get("tail_lines", 120)),
                        filter_mode=str(data.get("filter_mode", "all")),
                        pattern=str(data.get("pattern", "")),
                    )
                )
            elif self.path == "/exec":
                res = _dispatch_on_game_thread(
                    lambda: _execute_python(str(data.get("code", "")))
                )
            else:
                self._send_json(404, {"ok": False, "error": f"Unknown endpoint: {self.path}"})
                return
            self._send_json(200, res)
        except Exception as exc:
            self._send_json(500, {"ok": False, "error": str(exc)})


def start_bridge(port: int | None = None) -> int:
    """Idempotently start the localhost HTTP server and Slate tick dispatcher."""
    global _SERVER, _SERVER_THREAD, _TICK_HANDLE, DEFAULT_PORT
    with _LOCK:
        if _SERVER is not None:
            return DEFAULT_PORT
        if port is not None:
            DEFAULT_PORT = int(port)
        _TICK_HANDLE = unreal.register_slate_post_tick_callback(_on_slate_post_tick)
        _SERVER = ThreadingHTTPServer(("127.0.0.1", DEFAULT_PORT), _BridgeHandler)
        _SERVER.daemon_threads = True
        _SERVER_THREAD = threading.Thread(
            target=_SERVER.serve_forever,
            name="AntigravityUEBridge",
            daemon=True,
        )
        _SERVER_THREAD.start()
        unreal.log(f"[AntigravityUE] Visual Loop HTTP Bridge listening on http://127.0.0.1:{DEFAULT_PORT}")
        return DEFAULT_PORT


def stop_bridge() -> None:
    """Cleanly stop the HTTP bridge and unregister the Slate tick callback."""
    global _SERVER, _SERVER_THREAD, _TICK_HANDLE
    with _LOCK:
        if _SERVER is not None:
            _SERVER.shutdown()
            _SERVER.server_close()
            _SERVER = None
        if _TICK_HANDLE is not None:
            try:
                unreal.unregister_slate_post_tick_callback(_TICK_HANDLE)
            except Exception:
                pass
            _TICK_HANDLE = None
        _SERVER_THREAD = None
        unreal.log("[AntigravityUE] Visual Loop HTTP Bridge stopped.")
