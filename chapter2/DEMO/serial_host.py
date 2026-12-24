# -*- coding: utf-8 -*-
"""
串口上位机 —— 配合第2章 DEMO 下位机（NUCLEO-F103RB）使用

下位机功能回顾：
  - LD2 (PA5) 每 500ms 闪烁
  - 每 100ms 读取 B1 (PC13)，状态变化时通过 USART2 (9600bps) 打印：
        "B1 key pressed"  /  "B1 key released"
  - 上电打印 "===== system running ====="

上位机功能：
  1. 枚举本机串口，默认 9600bps 打开，实时显示接收内容
  2. 解析按键打印信息，用大号状态灯直观显示 B1 当前状态
  3. 可向下位机发送任意数据（演示双向通信）

依赖安装：  pip install pyserial
运行方式：  python serial_host.py
"""

import queue
import threading
import tkinter as tk
from tkinter import ttk, scrolledtext, messagebox

import serial
from serial.tools import list_ports


class SerialHostApp:
    """串口上位机主窗口"""

    def __init__(self, root):
        self.root = root
        self.root.title("HAL 实战 · 串口上位机（配套 NUCLEO-F103RB DEMO）")
        self.root.geometry("560x480")

        self.ser = None                 # 串口对象
        self.rx_thread = None           # 接收线程
        self.rx_running = False         # 接收线程运行标志
        self.rx_queue = queue.Queue()   # 接收数据队列（线程安全，传递给 UI）

        self._build_ui()
        self._refresh_ports()
        # 每 100ms 从队列取出接收数据刷新界面（避免跨线程直接操作控件）
        self.root.after(100, self._poll_rx_queue)

    # ------------------------- 界面搭建 -------------------------
    def _build_ui(self):
        # 顶部：串口选择与打开/关闭
        top = ttk.Frame(self.root, padding=8)
        top.pack(fill=tk.X)

        ttk.Label(top, text="串口:").pack(side=tk.LEFT)
        self.cbo_port = ttk.Combobox(top, width=12, state="readonly")
        self.cbo_port.pack(side=tk.LEFT, padx=4)

        ttk.Label(top, text="波特率:").pack(side=tk.LEFT)
        self.cbo_baud = ttk.Combobox(top, width=8, state="readonly",
                                     values=["9600", "115200"])
        self.cbo_baud.current(0)        # 下位机固定 9600bps
        self.cbo_baud.pack(side=tk.LEFT, padx=4)

        self.btn_open = ttk.Button(top, text="打开串口", command=self._toggle_serial)
        self.btn_open.pack(side=tk.LEFT, padx=4)
        ttk.Button(top, text="刷新", command=self._refresh_ports).pack(side=tk.LEFT)

        # 中部：B1 按键状态指示灯（解析下位机打印后更新）
        mid = ttk.LabelFrame(self.root, text=" B1 按键状态 ", padding=8)
        mid.pack(fill=tk.X, padx=8)
        self.lbl_key = tk.Label(mid, text="未 知", font=("微软雅黑", 24, "bold"),
                                bg="gray", fg="white", pady=6)
        self.lbl_key.pack(fill=tk.X)

        # LD2 小灯：与下位机板载 LED 同步闪烁（下位机每次翻转时打印 LD2 ON/OFF）
        led_frame = ttk.LabelFrame(self.root, text=" LD2 状态（与板载灯同步） ", padding=8)
        led_frame.pack(fill=tk.X, padx=8, pady=6)
        self.lbl_led = tk.Label(led_frame, text="●", font=("微软雅黑", 36),
                                fg="gray")
        self.lbl_led.pack()

        # 接收显示区
        self.txt_rx = scrolledtext.ScrolledText(self.root, height=12,
                                                font=("Consolas", 10))
        self.txt_rx.pack(fill=tk.BOTH, expand=True, padx=8, pady=6)

        # 底部：发送区
        bottom = ttk.Frame(self.root, padding=8)
        bottom.pack(fill=tk.X)
        self.ent_tx = ttk.Entry(bottom)
        self.ent_tx.pack(side=tk.LEFT, fill=tk.X, expand=True)
        ttk.Button(bottom, text="发送", command=self._send).pack(side=tk.LEFT, padx=4)

    # ------------------------- 串口管理 -------------------------
    def _refresh_ports(self):
        """刷新本机可用串口列表"""
        ports = [p.device for p in list_ports.comports()]
        self.cbo_port["values"] = ports
        if ports and not self.cbo_port.get():
            self.cbo_port.current(0)    # 默认选第一个（通常就是 ST-Link 虚拟串口）

    def _toggle_serial(self):
        """打开 / 关闭串口"""
        if self.ser and self.ser.is_open:
            self._close_serial()
            return
        port = self.cbo_port.get()
        if not port:
            messagebox.showwarning("提示", "请先选择串口")
            return
        try:
            # 打开串口：超时 0.1s，接收线程以阻塞短读方式轮询
            self.ser = serial.Serial(port, int(self.cbo_baud.get()), timeout=0.1)
        except serial.SerialException as e:
            messagebox.showerror("打开失败", str(e))
            return
        self.rx_running = True
        # 启动后台接收线程，避免阻塞 UI
        self.rx_thread = threading.Thread(target=self._rx_loop, daemon=True)
        self.rx_thread.start()
        self.btn_open.config(text="关闭串口")
        self._log(f"[打开 {port} @ {self.cbo_baud.get()}bps]\n")

    def _close_serial(self):
        self.rx_running = False
        if self.ser:
            self.ser.close()
        self.btn_open.config(text="打开串口")
        self._log("[串口已关闭]\n")

    # ------------------------- 数据收发 -------------------------
    def _rx_loop(self):
        """后台接收线程：读到数据就放入队列，由 UI 线程统一显示"""
        buf = b""
        while self.rx_running:
            data = self.ser.read(64)
            if not data:
                continue
            buf += data
            # 按行切分，下位机每条打印以 \r\n 结尾
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                self.rx_queue.put(line.decode(errors="replace").strip())

    def _poll_rx_queue(self):
        """UI 线程定时取接收数据"""
        try:
            while True:
                line = self.rx_queue.get_nowait()
                self._log(line + "\n")
                self._update_key_state(line)
                self._update_led_state(line)
        except queue.Empty:
            pass
        self.root.after(100, self._poll_rx_queue)

    def _update_key_state(self, line):
        """根据下位机打印内容更新按键状态灯"""
        if "pressed" in line:
            self.lbl_key.config(text="按 下", bg="green")
        elif "released" in line:
            self.lbl_key.config(text="释 放", bg="red")

    def _update_led_state(self, line):
        """根据下位机打印内容同步 LD2 小灯（LD2 ON/OFF）"""
        if line.startswith("LD2 ON"):
            self.lbl_led.config(fg="lime green")
        elif line.startswith("LD2 OFF"):
            self.lbl_led.config(fg="gray")

    def _send(self):
        """发送输入框内容到下位机"""
        if not (self.ser and self.ser.is_open):
            messagebox.showwarning("提示", "请先打开串口")
            return
        text = self.ent_tx.get()
        if text:
            self.ser.write(text.encode())

    # ------------------------- 工具 -------------------------
    def _log(self, text):
        self.txt_rx.insert(tk.END, text)
        self.txt_rx.see(tk.END)         # 自动滚动到最新一行

    def on_close(self):
        self._close_serial()
        self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    app = SerialHostApp(root)
    root.protocol("WM_DELETE_WINDOW", app.on_close)
    root.mainloop()
