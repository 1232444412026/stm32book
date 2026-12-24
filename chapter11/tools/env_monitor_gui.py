# -*- coding: utf-8 -*-
"""智能环境监测站 · 上位机调试助手

功能：
  1) TCP 服务端：监听端口，接收 ESP8266 上报的 JSON（{"t":28.0,"h":16,"lux":485}）；
  2) 串口：打开板载 VCP（USART2），接收 [DATA]/[KEY] 日志，也可向板子发命令；
  3) 同屏显示：温度/湿度/光照/报警/MODE 数值卡片 + 实时曲线 + 彩色日志；
  4) 记录可导出为 CSV。

运行：python env_monitor_gui.py
依赖：Python 3.8+（tkinter 自带）、pyserial
"""

import csv
import json
import queue
import re
import socket
import threading
import time
import tkinter as tk
from collections import deque
from tkinter import filedialog, messagebox, ttk

try:
    import serial
    import serial.tools.list_ports
except ImportError:  # pyserial 未安装时仍可只用 TCP
    serial = None

# ---------------------------------------------------------------- 参数
TCP_HOST = "0.0.0.0"          # 监听所有网卡，板子/手机都能连
TCP_PORT = 9000               # 与 bsp_esp8266.h 的 ESP8266_SERVER_PORT 一致
# 说明：8080 常被 WPS 的 ApplicationWebServer 等服务占用，绑定会报 WinError 10013
BAUD_LIST = ["115200", "9600", "57600", "230400"]
MAX_POINTS = 120              # 曲线保留点数

DATA_RE = re.compile(
    r"T=(-?\d+(?:\.\d+)?)C[\s,]+H=(\d+)%?[\s,]+Lux\s*=\s*(\d+)(?:[\s,]+Alarm\s*=\s*(\d))?",
    re.I)
MODE_RE = re.compile(r"mode\s*->\s*(\d)")

COLOR_BG = "#eef1f5"          # 窗口底色
COLOR_PANEL = "#ffffff"       # 卡片/面板底色
COLOR_TEXT = "#1f2328"        # 主文字
COLOR_DIM = "#5f6b7a"         # 次要文字
COLOR_TEMP = "#d84315"        # 温度：砖红
COLOR_HUMI = "#1565c0"        # 湿度：深蓝
COLOR_LUX = "#ef8f00"         # 光照：琥珀
COLOR_OK = "#2e7d32"          # 正常/绿色
COLOR_ERR = "#c62828"         # 报警/红色


class TcpServer(object):
    """极简 TCP 服务端：多客户端接收 + 广播发送。"""

    def __init__(self, on_line, on_event):
        self.on_line = on_line
        self.on_event = on_event
        self.sock = None
        self.clients = []
        self.lock = threading.Lock()
        self.running = False

    def start(self, host, port):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind((host, port))
        self.sock.listen(4)
        self.running = True
        threading.Thread(target=self._accept_loop, daemon=True).start()
        self.on_event("TCP 已监听 %s:%d" % (host, port))

    def _accept_loop(self):
        while self.running:
            try:
                conn, addr = self.sock.accept()
            except OSError:
                return
            with self.lock:
                self.clients.append(conn)
            self.on_event("客户端接入 %s:%d" % addr)
            threading.Thread(target=self._client_loop, args=(conn, addr),
                             daemon=True).start()

    def _client_loop(self, conn, addr):
        buf = b""
        conn.settimeout(1.0)
        while self.running:
            try:
                chunk = conn.recv(512)
            except socket.timeout:
                continue
            except OSError:
                break
            if not chunk:
                break
            buf += chunk
            # 固件发的是不带换行的 JSON，按大括号配对切帧
            while True:
                obj, buf = split_json(buf)
                if obj is None:
                    break
                self.on_line(obj, addr)
        with self.lock:
            if conn in self.clients:
                self.clients.remove(conn)
        try:
            conn.close()
        except OSError:
            pass
        self.on_event("客户端断开 %s:%d" % addr)

    def send(self, text):
        data = text.encode("utf-8")
        with self.lock:
            for c in list(self.clients):
                try:
                    c.sendall(data)
                except OSError:
                    pass
        return len(self.clients)

    def stop(self):
        self.running = False
        try:
            self.sock.close()
        except Exception:
            pass
        with self.lock:
            for c in self.clients:
                try:
                    c.close()
                except OSError:
                    pass
            self.clients = []


def split_json(buf):
    """从字节缓冲里取出一个完整的 {...}，返回 (dict, 剩余缓冲)。"""
    start = buf.find(b"{")
    if start < 0:
        return None, buf[max(0, len(buf) - 1):]
    depth = 0
    for i in range(start, len(buf)):
        ch = buf[i:i + 1]
        if ch == b"{":
            depth += 1
        elif ch == b"}":
            depth -= 1
            if depth == 0:
                raw = buf[start:i + 1]
                rest = buf[i + 1:]
                try:
                    return json.loads(raw.decode("utf-8", "ignore")), rest
                except ValueError:
                    return None, rest
    return None, buf[start:]


def local_ip():
    """取本机局域网 IP（写进固件 ESP8266_SERVER_IP 用）。"""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("8.8.8.8", 80))       # 不会真的发包，只为拿到出口网卡地址
        return s.getsockname()[0]
    except OSError:
        return "127.0.0.1"
    finally:
        s.close()


def first_free_port(start, count=8):
    """从 start 开始找一个能绑定的端口。"""
    for p in range(start, start + count):
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            s.bind((TCP_HOST, p))
            return p
        except OSError:
            continue
        finally:
            s.close()
    return None


class SerialPort(object):
    """串口收发线程。"""

    def __init__(self, on_line, on_event):
        self.on_line = on_line
        self.on_event = on_event
        self.port = None
        self.running = False

    def open(self, name, baud):
        self.port = serial.Serial(name, int(baud), timeout=0.2)
        self.running = True
        threading.Thread(target=self._loop, daemon=True).start()
        self.on_event("串口已打开 %s @ %s" % (name, baud))

    def _loop(self):
        buf = b""
        while self.running and self.port:
            try:
                chunk = self.port.read(256)
            except Exception:
                break
            if not chunk:
                continue
            buf += chunk
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                text = line.decode("gb18030", "ignore").strip("\r")
                if text:
                    self.on_line(text)
        self.on_event("串口已关闭")

    def send(self, text):
        if self.port and self.port.is_open:
            self.port.write(text.encode("gb18030", "ignore"))

    def close(self):
        self.running = False
        try:
            if self.port:
                self.port.close()
        except Exception:
            pass


class App(object):
    def __init__(self, root):
        self.root = root
        self.root.title("智能环境监测站 · 上位机调试助手")
        self.root.configure(bg=COLOR_BG)
        self.root.geometry("1180x760")

        self.events = queue.Queue()
        self.records = []                     # (time, src, t, h, lux, alarm)
        self.series = {
            "temp": deque(maxlen=MAX_POINTS),
            "humi": deque(maxlen=MAX_POINTS),
            "lux": deque(maxlen=MAX_POINTS),
        }
        self.state = {"t": None, "h": None, "lux": None, "alarm": None, "mode": None}
        self.ip_text = local_ip()

        self.tcp = TcpServer(self._tcp_data, self._tcp_event)
        self.ser = SerialPort(self._ser_line, self._ser_event)

        self._build_ui()
        self._refresh_ports()
        self.root.after(100, self._pump)

    # ------------------------------------------------------------ UI
    def _build_ui(self):
        top = tk.Frame(self.root, bg=COLOR_PANEL, padx=10, pady=8)
        top.pack(fill="x")

        # TCP
        tk.Label(top, text="TCP 监听端口", bg=COLOR_PANEL, fg=COLOR_TEXT).pack(side="left")
        self.ent_port = tk.Entry(top, width=7, bg="#e3e8ef", fg=COLOR_TEXT,
                                 insertbackground=COLOR_TEXT, relief="flat")
        self.ent_port.insert(0, str(TCP_PORT))
        self.ent_port.pack(side="left", padx=(4, 8))
        self.btn_tcp = tk.Button(top, text="启动监听", width=9, relief="flat",
                                 bg="#0e639c", fg="white", activebackground="#1565c0",
                                 command=self._toggle_tcp)
        self.btn_tcp.pack(side="left", padx=(0, 18))

        # 串口
        tk.Label(top, text="串口", bg=COLOR_PANEL, fg=COLOR_TEXT).pack(side="left")
        self.cmb_port = ttk.Combobox(top, width=14, state="readonly")
        self.cmb_port.pack(side="left", padx=4)
        self.cmb_baud = ttk.Combobox(top, width=7, state="readonly", values=BAUD_LIST)
        self.cmb_baud.set("115200")
        self.cmb_baud.pack(side="left", padx=4)
        tk.Button(top, text="刷新", width=5, relief="flat", bg="#e3e8ef", fg=COLOR_TEXT,
                  command=self._refresh_ports).pack(side="left", padx=2)
        self.btn_ser = tk.Button(top, text="打开串口", width=9, relief="flat",
                                 bg="#0e639c", fg="white", activebackground="#1565c0",
                                 command=self._toggle_serial)
        self.btn_ser.pack(side="left", padx=4)

        self.lbl_stat = tk.Label(self.root, text="本机 IP: %s" % local_ip(),
                                 bg=COLOR_BG, fg=COLOR_DIM, anchor="w")
        self.lbl_stat.pack(fill="x", padx=16, pady=(2, 0))

        # 数值卡片
        cards = tk.Frame(self.root, bg=COLOR_BG)
        cards.pack(fill="x", padx=10, pady=(8, 0))
        self.card_temp = self._card(cards, "温度", "℃", COLOR_TEMP)
        self.card_humi = self._card(cards, "湿度", "%RH", COLOR_HUMI)
        self.card_lux = self._card(cards, "光照", "lx", COLOR_LUX)
        self.card_mode = self._card(cards, "MODE", "", COLOR_OK)
        self.card_alarm = self._card(cards, "报警", "", COLOR_ERR)

        # 曲线
        charts = tk.Frame(self.root, bg=COLOR_BG)
        charts.pack(fill="both", expand=True, padx=10, pady=8)
        self.cv_th = tk.Canvas(charts, bg="#ffffff", highlightthickness=0, height=210)
        self.cv_th.pack(side="left", fill="both", expand=True, padx=(0, 6))
        self.cv_lux = tk.Canvas(charts, bg="#ffffff", highlightthickness=0, height=210)
        self.cv_lux.pack(side="left", fill="both", expand=True, padx=(6, 0))

        # 日志
        logf = tk.Frame(self.root, bg=COLOR_BG)
        logf.pack(fill="both", expand=True, padx=10, pady=(0, 8))
        self.txt = tk.Text(logf, bg="#ffffff", fg=COLOR_TEXT, insertbackground=COLOR_TEXT,
                           relief="flat", height=9, wrap="none")
        sb = tk.Scrollbar(logf, command=self.txt.yview)
        self.txt.configure(yscrollcommand=sb.set)
        self.txt.pack(side="left", fill="both", expand=True)
        sb.pack(side="right", fill="y")
        self.txt.tag_config("tcp", foreground=COLOR_OK)
        self.txt.tag_config("ser", foreground=COLOR_HUMI)
        self.txt.tag_config("info", foreground=COLOR_DIM)
        self.txt.tag_config("err", foreground=COLOR_ERR)
        self.txt.tag_config("tx", foreground=COLOR_LUX)

        # 发送区
        sendf = tk.Frame(self.root, bg=COLOR_PANEL, padx=10, pady=8)
        sendf.pack(fill="x")
        tk.Label(sendf, text="发送", bg=COLOR_PANEL, fg=COLOR_TEXT).pack(side="left")
        self.ent_send = tk.Entry(sendf, bg="#e3e8ef", fg=COLOR_TEXT,
                                 insertbackground=COLOR_TEXT, relief="flat")
        self.ent_send.insert(0, "AT\r\n")
        self.ent_send.pack(side="left", fill="x", expand=True, padx=6)
        self.ent_send.bind("<Return>", lambda e: self._send())
        tk.Button(sendf, text="发串口", width=8, relief="flat", bg="#e3e8ef",
                  fg=COLOR_TEXT, command=lambda: self._send("ser")).pack(side="left", padx=2)
        tk.Button(sendf, text="发 TCP", width=8, relief="flat", bg="#e3e8ef",
                  fg=COLOR_TEXT, command=lambda: self._send("tcp")).pack(side="left", padx=2)
        tk.Button(sendf, text="导出 CSV", width=9, relief="flat", bg="#e3e8ef",
                  fg=COLOR_TEXT, command=self._export).pack(side="left", padx=(12, 2))
        tk.Button(sendf, text="清空", width=6, relief="flat", bg="#e3e8ef",
                  fg=COLOR_TEXT, command=self._clear).pack(side="left", padx=2)

    def _card(self, parent, title, unit, color):
        f = tk.Frame(parent, bg=COLOR_PANEL, padx=12, pady=8)
        f.pack(side="left", fill="x", expand=True, padx=4)
        tk.Label(f, text=title, bg=COLOR_PANEL, fg=COLOR_DIM).pack(anchor="w")
        row = tk.Frame(f, bg=COLOR_PANEL)
        row.pack(anchor="w")
        val = tk.Label(row, text="--", bg=COLOR_PANEL, fg=color,
                       font=("Consolas", 22, "bold"))
        val.pack(side="left")
        tk.Label(row, text=" " + unit, bg=COLOR_PANEL, fg=COLOR_DIM).pack(side="left")
        return val

    # ------------------------------------------------------------ 连接
    def _toggle_tcp(self):
        if self.tcp.running:
            self.tcp.stop()
            self.btn_tcp.configure(text="启动监听")
            self._log("info", "TCP 已停止监听")
            return
        try:
            port = int(self.ent_port.get())
            self.tcp.start(TCP_HOST, port)
        except OSError as exc:
            tip = ""
            if getattr(exc, "errno", 0) in (10013, 10048):
                free = first_free_port(port + 1)
                tip = ("\n\n端口 %d 已被其它程序占用（或没有权限）。\n"
                       "可先点「停止监听」并把端口改成 %s 再试。"
                       % (port, free if free else "9000"))
            messagebox.showerror("TCP 监听失败", "%s%s" % (exc, tip))
            return
        except Exception as exc:
            messagebox.showerror("TCP", "监听失败：%s" % exc)
            return
        self.btn_tcp.configure(text="停止监听")

    def _refresh_ports(self):
        names = []
        if serial:
            names = [p.device for p in serial.tools.list_ports.comports()]
        self.cmb_port["values"] = names
        if names and not self.cmb_port.get():
            self.cmb_port.set(names[0])

    def _toggle_serial(self):
        if self.ser.running:
            self.ser.close()
            self.btn_ser.configure(text="打开串口")
            return
        name = self.cmb_port.get()
        if not name:
            messagebox.showinfo("串口", "没有可用串口，请先插好 USB 并点刷新")
            return
        try:
            self.ser.open(name, self.cmb_baud.get())
        except Exception as exc:
            messagebox.showerror("串口", "打开失败：%s" % exc)
            return
        self.btn_ser.configure(text="关闭串口")

    # ------------------------------------------------------------ 数据
    def _tcp_data(self, obj, addr):
        t = obj.get("t")
        h = obj.get("h")
        lux = obj.get("lux")
        self.events.put(("data", {"t": t, "h": h, "lux": lux, "src": "TCP"}))
        self.events.put(("log", "tcp", "TCP %s:%d  %s" % (addr[0], addr[1],
                                                          json.dumps(obj, ensure_ascii=False))))

    def _tcp_event(self, text):
        self.events.put(("log", "info", text))

    def _ser_line(self, text):
        self.events.put(("log", "ser", text))
        m = DATA_RE.search(text)
        if m:
            self.events.put(("data", {
                "t": float(m.group(1)), "h": int(m.group(2)),
                "lux": int(m.group(3)),
                "alarm": int(m.group(4)) if m.group(4) is not None else None,
                "src": "串口",
            }))
            return
        m = MODE_RE.search(text)
        if m:
            self.events.put(("mode", int(m.group(1))))

    def _ser_event(self, text):
        self.events.put(("log", "info", text))

    # ------------------------------------------------------------ 界面刷新
    def _pump(self):
        try:
            while True:
                item = self.events.get_nowait()
                kind = item[0]
                if kind == "log":
                    self._log(item[1], item[2])
                elif kind == "data":
                    self._apply(item[1])
                elif kind == "mode":
                    self._apply_mode(item[1])
        except queue.Empty:
            pass
        self.lbl_stat.configure(
            text="本机 IP: %s    TCP: %s   串口: %s" % (
                self.ip_text,
                ("监听 %s" % self.ent_port.get()) if self.tcp.running else "未启动",
                self.cmb_port.get() if self.ser.running else "未打开"))
        self._draw()
        self.root.after(200, self._pump)

    def _apply(self, d):
        if d.get("t") is not None:
            self.state["t"] = d["t"]
            self.series["temp"].append(float(d["t"]))
            self.card_temp.configure(text="%.1f" % float(d["t"]))
        if d.get("h") is not None:
            self.state["h"] = d["h"]
            self.series["humi"].append(float(d["h"]))
            self.card_humi.configure(text="%d" % int(d["h"]))
        if d.get("lux") is not None:
            self.state["lux"] = d["lux"]
            self.series["lux"].append(float(d["lux"]))
            self.card_lux.configure(text="%d" % int(d["lux"]))
        if d.get("alarm") is not None:
            self.state["alarm"] = d["alarm"]
            self.card_alarm.configure(text="ALARM" if d["alarm"] else "正常",
                                      fg=COLOR_ERR if d["alarm"] else COLOR_OK)
        self.records.append((time.strftime("%H:%M:%S"), d.get("src", ""),
                             d.get("t"), d.get("h"), d.get("lux"), d.get("alarm")))

    def _apply_mode(self, mode):
        self.state["mode"] = mode
        self.card_mode.configure(text=str(mode))

    def _log(self, tag, text):
        self.txt.insert("end", "%s  %s\n" % (time.strftime("%H:%M:%S"), text), tag)
        self.txt.see("end")

    # ------------------------------------------------------------ 绘图
    def _draw(self):
        self._draw_th()
        self._draw_lux()

    def _chart_frame(self, cv, title):
        cv.delete("all")
        w = max(cv.winfo_width(), 10)
        h = max(cv.winfo_height(), 10)
        cv.create_rectangle(0, 0, w - 1, h - 1, outline="#c9d2de")
        cv.create_text(8, 8, text=title, fill=COLOR_DIM, anchor="nw")
        return w, h

    def _poly(self, cv, values, color, w, h, vmin, vmax, pad=26):
        n = len(values)
        if n < 2:
            return
        span = max(vmax - vmin, 1e-6)
        step = (w - 2 * pad) / float(MAX_POINTS - 1)
        pts = []
        for i, v in enumerate(values):
            x = pad + i * step
            y = h - pad - (v - vmin) / span * (h - 2 * pad)
            pts.extend([x, y])
        cv.create_line(*pts, fill=color, width=2, smooth=True)

    def _draw_th(self):
        cv = self.cv_th
        w, h = self._chart_frame(cv, "温度(℃) / 湿度(%)")
        tvals = list(self.series["temp"])
        hvals = list(self.series["humi"])
        if not tvals and not hvals:
            return
        tmin = min(tvals) if tvals else 0
        tmax = max(tvals) if tvals else 1
        hmin = min(hvals) if hvals else 0
        hmax = max(hvals) if hvals else 1
        tmin, tmax = tmin - 0.5, tmax + 0.5
        hmin, hmax = hmin - 2, hmax + 2
        self._poly(cv, tvals, COLOR_TEMP, w, h, tmin, tmax)
        self._poly(cv, hvals, COLOR_HUMI, w, h, hmin, hmax)
        cv.create_text(w - 8, 10, text="温度 %.1f" % (tvals[-1] if tvals else 0),
                       fill=COLOR_TEMP, anchor="ne")
        cv.create_text(w - 8, 28, text="湿度 %d" % (hvals[-1] if hvals else 0),
                       fill=COLOR_HUMI, anchor="ne")

    def _draw_lux(self):
        cv = self.cv_lux
        w, h = self._chart_frame(cv, "光照(lx)")
        vals = list(self.series["lux"])
        if not vals:
            return
        vmin, vmax = 0, max(max(vals) * 1.1, 100)
        self._poly(cv, vals, COLOR_LUX, w, h, vmin, vmax)
        cv.create_text(w - 8, 10, text="%.0f lx" % vals[-1],
                       fill=COLOR_LUX, anchor="ne")

    # ------------------------------------------------------------ 其它
    def _send(self, where=None):
        text = self.ent_send.get()
        if where in (None, "ser"):
            self.ser.send(text)
            self._log("tx", "TX(串口) " + text.replace("\r\n", "\\r\\n"))
        if where == "tcp":
            if not self.tcp.running:
                self._log("err", "TCP 未启动")
                return
            n = self.tcp.send(text)
            self._log("tx", "TX(TCP,%d 客户端) %s" % (n, text))

    def _export(self):
        if not self.records:
            messagebox.showinfo("导出", "还没有数据")
            return
        path = filedialog.asksaveasfilename(defaultextension=".csv",
                                            filetypes=[("CSV", "*.csv")],
                                            initialfile="env_log.csv")
        if not path:
            return
        with open(path, "w", newline="", encoding="utf-8-sig") as f:
            wr = csv.writer(f)
            wr.writerow(["时间", "来源", "温度", "湿度", "光照", "报警"])
            wr.writerows(self.records)
        self._log("info", "已导出 " + path)

    def _clear(self):
        self.txt.delete("1.0", "end")
        self.records = []
        for k in self.series:
            self.series[k].clear()
        for k in ("t", "h", "lux", "alarm", "mode"):
            self.state[k] = None
        for card in (self.card_temp, self.card_humi, self.card_lux,
                     self.card_mode, self.card_alarm):
            card.configure(text="--")

    def on_close(self):
        self.ser.close()
        self.tcp.stop()
        self.root.destroy()


def main():
    root = tk.Tk()
    app = App(root)
    root.protocol("WM_DELETE_WINDOW", app.on_close)
    root.mainloop()


if __name__ == "__main__":
    main()
