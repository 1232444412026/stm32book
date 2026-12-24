# -*- coding: utf-8 -*-
"""
Keil 自动化 MCP 服务器

功能：通过 MCP 协议暴露工具给 AI 调用，实现编译、烧录、串口交互、错误分析

暴露工具：
  - keil_build      : 调用 UV4 命令行编译 Keil 工程
  - keil_flash      : 调用 UV4 命令行烧录程序到目标板
  - serial_list     : 枚举本机可用串口
  - serial_open     : 打开指定串口
  - serial_read     : 读取串口已接收的数据
  - serial_send     : 发送数据到串口
  - serial_close    : 关闭串口
  - error_analyze   : 分析编译/烧录/运行时日志，给出诊断建议
  - read_build_log  : 读取最近一次编译日志全文

运行方式：
  python keil_mcp_server.py
  然后在支持 MCP 的 IDE 中通过 stdio 连接即可

依赖：pyserial（串口读写）
  pip install pyserial
"""

import json
import sys
import subprocess
import threading
import queue
import os

import serial
from serial.tools import list_ports

# ---------------------------------------------------------------------------
# 全局状态
# ---------------------------------------------------------------------------
_g_serial = None          # 当前打开的串口对象
_g_rx_queue = queue.Queue()  # 串口接收数据队列
_g_rx_thread = None       # 接收线程
_g_rx_running = False     # 接收线程运行标志

# 默认工程路径（可运行时通过参数覆盖）
_DEFAULT_UVPROJX = r"d:\HAL_TraeCode_Book\chapter2\DEMO\MDK-ARM\DEMO.uvprojx"
_DEFAULT_BUILD_LOG = r"d:\HAL_TraeCode_Book\chapter2\DEMO\MDK-ARM\build.log"
_DEFAULT_UV4 = r"C:\Keil_v5\UV4\UV4.exe"

# ---------------------------------------------------------------------------
# MCP 协议基础实现（JSON-RPC 2.0 over stdio）
# ---------------------------------------------------------------------------

REQUEST_ID_NONE = object()


def _send(obj):
    """通过 stdout 发送 JSON-RPC 消息"""
    payload = json.dumps(obj, ensure_ascii=False)
    sys.stdout.write(payload + "\n")
    sys.stdout.flush()


def _readline():
    """从 stdin 读取一行 JSON"""
    try:
        line = sys.stdin.readline()
        if not line:
            return None
        return json.loads(line)
    except json.JSONDecodeError:
        return None


# ---------------------------------------------------------------------------
# 工具实现
# ---------------------------------------------------------------------------

def _tool_keil_build(args):
    """编译 Keil 工程"""
    uvprojx = args.get("uvprojx", _DEFAULT_UVPROJX)
    log_path = args.get("log", _DEFAULT_BUILD_LOG)
    uv4 = args.get("uv4", _DEFAULT_UV4)
    if not os.path.isfile(uv4):
        return {"success": False, "error": f"UV4 未找到: {uv4}"}
    if not os.path.isfile(uvprojx):
        return {"success": False, "error": f"工程文件未找到: {uvprojx}"}
    cmd = [uv4, "-b", uvprojx, "-j0", "-o", log_path]
    proc = subprocess.run(cmd, capture_output=True, text=True)
    # 编译结果在日志中
    log = ""
    if os.path.isfile(log_path):
        with open(log_path, "r", encoding="utf-8", errors="replace") as f:
            log = f.read()
    errors = [l for l in log.splitlines() if "Error(s)" in l and not l.strip().endswith("0 Error(s)")]
    warnings = [l for l in log.splitlines() if "Warning(s)" in l and not l.strip().endswith("0 Warning(s)")]
    return {
        "success": proc.returncode == 0 and not errors,
        "returncode": proc.returncode,
        "log_summary": _last_n_lines(log, 6),
        "log_path": log_path,
        "has_errors": bool(errors),
        "has_warnings": bool(warnings)
    }


def _tool_keil_flash(args):
    """烧录程序到目标板"""
    uvprojx = args.get("uvprojx", _DEFAULT_UVPROJX)
    uv4 = args.get("uv4", _DEFAULT_UV4)
    if not os.path.isfile(uv4):
        return {"success": False, "error": f"UV4 未找到: {uv4}"}
    cmd = [uv4, "-f", uvprojx, "-j0"]
    proc = subprocess.run(cmd, capture_output=True, text=True)
    # flash 日志通常写到同一目录
    log_path = os.path.join(os.path.dirname(uvprojx), "flash.log")
    log = ""
    if os.path.isfile(log_path):
        with open(log_path, "r", encoding="utf-8", errors="replace") as f:
            log = f.read()
    return {
        "success": proc.returncode == 0,
        "returncode": proc.returncode,
        "stdout": proc.stdout[-2000:] if proc.stdout else "",
        "stderr": proc.stderr[-1000:] if proc.stderr else "",
        "log_path": log_path if os.path.isfile(log_path) else None,
        "log_summary": _last_n_lines(log, 10)
    }


def _tool_serial_list(args):
    """枚举可用串口"""
    ports = []
    for p in list_ports.comports():
        ports.append({"device": p.device, "description": p.description, "hwid": p.hwid})
    return {"ports": ports}


def _tool_serial_open(args):
    """打开串口"""
    global _g_serial, _g_rx_thread, _g_rx_running
    if _g_serial and _g_serial.is_open:
        _g_serial.close()
    port = args.get("port")
    baud = int(args.get("baud", 9600))
    timeout = float(args.get("timeout", 0.1))
    if not port:
        return {"success": False, "error": "缺少 port 参数"}
    try:
        _g_serial = serial.Serial(port, baud, timeout=timeout)
    except serial.SerialException as e:
        return {"success": False, "error": str(e)}
    _g_rx_running = True
    _g_rx_thread = threading.Thread(target=_rx_loop, daemon=True)
    _g_rx_thread.start()
    return {"success": True, "port": port, "baud": baud}


def _rx_loop():
    """后台接收线程"""
    global _g_rx_running
    buf = b""
    while _g_rx_running:
        try:
            data = _g_serial.read(64)
        except (serial.SerialException, OSError):
            break
        if not data:
            continue
        buf += data
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            _g_rx_queue.put(line.decode(errors="replace").strip())


def _tool_serial_read(args):
    """读取串口已接收的数据"""
    lines = []
    try:
        while True:
            lines.append(_g_rx_queue.get_nowait())
    except queue.Empty:
        pass
    return {"lines": lines, "count": len(lines)}


def _tool_serial_send(args):
    """发送数据到串口"""
    if not (_g_serial and _g_serial.is_open):
        return {"success": False, "error": "串口未打开"}
    text = args.get("text", "")
    _g_serial.write(text.encode())
    return {"success": True, "sent_bytes": len(text)}


def _tool_serial_close(args):
    """关闭串口"""
    global _g_rx_running
    _g_rx_running = False
    if _g_serial:
        _g_serial.close()
    return {"success": True}


def _tool_error_analyze(args):
    """分析日志中的错误，给出诊断建议"""
    log = args.get("log", "")
    if not log:
        # 尝试读取默认日志
        bp = args.get("log_path", _DEFAULT_BUILD_LOG)
        if os.path.isfile(bp):
            with open(bp, "r", encoding="utf-8", errors="replace") as f:
                log = f.read()
    diagnosis = []
    lower = log.lower()
    if "undefined symbol" in lower:
        diagnosis.append("存在未定义符号（Undefined symbol），常见于缺少半主机配置。"
                         "建议：检查是否勾选了 Use MicroLIB，或补全 fputc/__use_no_semihosting 相关配置。")
    if "l6218e" in lower:
        diagnosis.append("链接错误 L6218E：符号未定义。需排查 startup 文件与 C 库重定向配置是否匹配。")
    if "flash download failed" in lower:
        diagnosis.append("烧录失败：检查 ST-Link 是否被其他程序占用，或手动在 Keil 中点 Download 一次。")
    if "error(s)" in lower and "0 error(s)" not in lower:
        diagnosis.append("编译存在错误，建议逐条查看上方具体 error 行并定位源文件。")
    if not diagnosis:
        diagnosis.append("未发现典型错误关键词，请提供完整日志以便进一步分析。")
    return {"diagnosis": diagnosis, "log_length": len(log)}


def _tool_read_build_log(args):
    """读取最近一次编译日志全文"""
    log_path = args.get("log_path", _DEFAULT_BUILD_LOG)
    if not os.path.isfile(log_path):
        return {"found": False, "error": f"日志不存在: {log_path}"}
    with open(log_path, "r", encoding="utf-8", errors="replace") as f:
        content = f.read()
    return {"found": True, "content": content, "path": log_path}


# ---------------------------------------------------------------------------
# 工具注册表与 Schema
# ---------------------------------------------------------------------------

TOOLS = {
    "keil_build": _tool_keil_build,
    "keil_flash": _tool_keil_flash,
    "serial_list": _tool_serial_list,
    "serial_open": _tool_serial_open,
    "serial_read": _tool_serial_read,
    "serial_send": _tool_serial_send,
    "serial_close": _tool_serial_close,
    "error_analyze": _tool_error_analyze,
    "read_build_log": _tool_read_build_log,
}

TOOLS_SCHEMA = [
    {
        "name": "keil_build",
        "description": "调用 Keil UV4 命令行编译指定 .uvprojx 工程，返回编译结果摘要和日志路径。",
        "inputSchema": {
            "type": "object",
            "properties": {
                "uvprojx": {"type": "string", "description": "Keil 工程 .uvprojx 完整路径，省略则使用默认 DEMO 工程"},
                "log": {"type": "string", "description": "编译日志输出路径"},
                "uv4": {"type": "string", "description": "UV4.exe 路径"}
            }
        }
    },
    {
        "name": "keil_flash",
        "description": "调用 Keil UV4 命令行烧录程序到目标板，返回烧录结果。",
        "inputSchema": {
            "type": "object",
            "properties": {
                "uvprojx": {"type": "string", "description": "Keil 工程 .uvprojx 完整路径"},
                "uv4": {"type": "string", "description": "UV4.exe 路径"}
            }
        }
    },
    {
        "name": "serial_list",
        "description": "枚举本机所有可用串口，返回设备名和描述。",
        "inputSchema": {"type": "object", "properties": {}}
    },
    {
        "name": "serial_open",
        "description": "打开指定串口并启动后台接收线程。",
        "inputSchema": {
            "type": "object",
            "properties": {
                "port": {"type": "string", "description": "串口设备名，如 COM3"},
                "baud": {"type": "integer", "description": "波特率，默认 9600"},
                "timeout": {"type": "number", "description": "读超时秒数，默认 0.1"}
            },
            "required": ["port"]
        }
    },
    {
        "name": "serial_read",
        "description": "读取串口后台接收线程已缓存的所有数据行。",
        "inputSchema": {"type": "object", "properties": {}}
    },
    {
        "name": "serial_send",
        "description": "向已打开的串口发送字符串数据。",
        "inputSchema": {
            "type": "object",
            "properties": {
                "text": {"type": "string", "description": "要发送的文本内容"}
            },
            "required": ["text"]
        }
    },
    {
        "name": "serial_close",
        "description": "关闭当前打开的串口。",
        "inputSchema": {"type": "object", "properties": {}}
    },
    {
        "name": "error_analyze",
        "description": "分析编译/烧录/运行时日志中的典型错误，给出诊断建议。",
        "inputSchema": {
            "type": "object",
            "properties": {
                "log": {"type": "string", "description": "日志内容字符串，省略则读取默认编译日志"},
                "log_path": {"type": "string", "description": "日志文件路径"}
            }
        }
    },
    {
        "name": "read_build_log",
        "description": "读取最近一次 Keil 编译日志的完整内容。",
        "inputSchema": {
            "type": "object",
            "properties": {
                "log_path": {"type": "string", "description": "日志文件路径"}
            }
        }
    },
]


# ---------------------------------------------------------------------------
# 辅助函数
# ---------------------------------------------------------------------------

def _last_n_lines(text, n):
    lines = text.splitlines()
    return "\n".join(lines[-n:]) if lines else ""


# ---------------------------------------------------------------------------
# MCP 主循环
# ---------------------------------------------------------------------------

def run_server():
    # 发送 stderr 到日志文件，避免污染 stdout（MCP 协议只认 stdout 的 JSON）
    sys.stderr = open(os.devnull, "w")

    # 握手：等待 InitializeRequest
    init_req = _readline()
    if init_req is None:
        return
    init_id = init_req.get("id", REQUEST_ID_NONE)
    _send({
        "jsonrpc": "2.0",
        "id": init_id,
        "result": {
            "protocolVersion": "2024-11-05",
            "capabilities": {"tools": {}},
            "serverInfo": {"name": "keil-mcp-server", "version": "1.0.0"}
        }
    })

    # 等待 InitializedNotification（客户端确认）
    while True:
        msg = _readline()
        if msg is None:
            break
        if msg.get("method") == "notifications/initialized":
            break

    while True:
        msg = _readline()
        if msg is None:
            break

        method = msg.get("method")
        req_id = msg.get("id", REQUEST_ID_NONE)
        params = msg.get("params", {})

        if method == "tools/list":
            _send({
                "jsonrpc": "2.0",
                "id": req_id,
                "result": {"tools": TOOLS_SCHEMA}
            })

        elif method == "tools/call":
            name = params.get("name")
            args = params.get("arguments", {})
            if name not in TOOLS:
                _send({
                    "jsonrpc": "2.0",
                    "id": req_id,
                    "error": {"code": -32601, "message": f"未知工具: {name}"}
                })
                continue
            try:
                result = TOOLS[name](args)
            except Exception as e:
                result = {"success": False, "error": str(e)}
            _send({
                "jsonrpc": "2.0",
                "id": req_id,
                "result": {"content": [{"type": "text", "text": json.dumps(result, ensure_ascii=False, indent=2)}]}
            })

        elif method == "ping":
            _send({"jsonrpc": "2.0", "id": req_id, "result": {}})


if __name__ == "__main__":
    run_server()
