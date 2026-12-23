"""
MindSpeak EEG viewer

Reads the 27-byte packets that the dongle (NINA central_uart -> FT231X) sends
over USB serial and plots the 8 ADS1299 channels live.

Packet: A0 | counter | 8 channels x 3 bytes (24-bit signed, big-endian) | C0

Usage:
    python eeg_viewer.py                 # auto-detects the FT231X port
    python eeg_viewer.py --port COM5     # or pick the port yourself
    python eeg_viewer.py --save run1.csv # also record filtered data (uV)
"""
import argparse
import sys
import time

import numpy as np
import serial
from serial.tools import list_ports
from scipy.signal import butter, iirnotch, tf2sos, sosfilt, sosfilt_zi
import pyqtgraph as pg
from pyqtgraph.Qt import QtCore, QtWidgets

# ---------------- settings (must match the PIC firmware) ----------------
BAUD = 460800
FS = 250                          # ADS1299 data rate (OUT_DATA_RATE_250SPS)
NCH = 8
GAIN = 24                         # ADS1299_GAIN_24 in Application.h
VREF = 4.5
UV = VREF / GAIN / 2**23 * 1e6    # counts -> microvolts (~0.0224 uV/count)
WIN = FS * 5                      # 5 s on screen
PKT_LEN, HEADER, FOOTER = 27, 0xA0, 0xC0
MAINS_HZ = 50                     # Egypt: 50 Hz

FTDI_VID = 0x0403                 # FT231X: VID 0403, PID 6015


def find_port():
    """Return the first FTDI serial port, or None."""
    for p in list_ports.comports():
        if p.vid == FTDI_VID:
            return p.device
    return None


def build_filter():
    return np.vstack([
        butter(2, 1, "highpass", fs=FS, output="sos"),       # remove DC/drift
        tf2sos(*iirnotch(MAINS_HZ, 30, fs=FS)),              # mains hum
        butter(4, 45, "lowpass", fs=FS, output="sos"),       # keep EEG bands
    ])


def decode(pkt):
    """24 channel bytes -> 8 signed ints."""
    b = np.frombuffer(bytes(pkt[2:26]), dtype=np.uint8).reshape(NCH, 3).astype(np.int32)
    v = (b[:, 0] << 16) | (b[:, 1] << 8) | b[:, 2]
    return np.where(v & 0x800000, v - (1 << 24), v)


def main():
    ap = argparse.ArgumentParser(description="MindSpeak EEG viewer")
    ap.add_argument("--port", help="serial port, e.g. COM5 (default: auto-detect FTDI)")
    ap.add_argument("--save", help="CSV file to record filtered data (uV)")
    ap.add_argument("--range", type=float, default=100, help="Y range in uV (default 100)")
    args = ap.parse_args()

    port = args.port or find_port()
    if not port:
        print("No FTDI port found. Plug in the dongle or use --port COMx.")
        print("Ports seen:", [p.device for p in list_ports.comports()])
        sys.exit(1)

    ser = serial.Serial(port, BAUD, timeout=0)
    ser.reset_input_buffer()
    print(f"Opened {port} at {BAUD} baud")

    sos = build_filter()
    state = {"zi": None, "buf": bytearray(), "last": None, "lost": 0,
             "good": 0, "t0": time.time()}
    data = np.zeros((WIN, NCH))

    out = None
    if args.save:
        out = open(args.save, "w", buffering=1)
        out.write("t_s,counter," + ",".join(f"ch{c + 1}_uV" for c in range(NCH)) + "\n")

    # ---------------- plots ----------------
    app = pg.mkQApp("MindSpeak EEG")
    win = pg.GraphicsLayoutWidget(title="MindSpeak EEG")
    win.resize(1100, 900)
    win.show()
    t_axis = np.arange(WIN) / FS - WIN / FS
    curves, first = [], None
    for ch in range(NCH):
        p = win.addPlot(row=ch, col=0)
        p.setLabel("left", f"Ch{ch + 1}", "uV")
        p.setYRange(-args.range, args.range)
        p.showGrid(x=True, y=True, alpha=0.3)
        if first is None:
            first = p
        else:
            p.setXLink(first)
        if ch < NCH - 1:
            p.getAxis("bottom").setStyle(showValues=False)
        else:
            p.setLabel("bottom", "time", "s")
        curves.append(p.plot(t_axis, data[:, ch], pen=pg.intColor(ch, NCH)))

    def update():
        nonlocal data
        try:
            state["buf"] += ser.read(ser.in_waiting or 1)
        except serial.SerialException as e:
            print("Serial error:", e)
            app.quit()
            return
        buf = state["buf"]
        rows, cnts = [], []
        while len(buf) >= PKT_LEN:
            i = buf.find(HEADER)
            if i < 0:
                buf.clear()
                break
            if i > 0:
                del buf[:i]
            if len(buf) < PKT_LEN:
                break
            if buf[PKT_LEN - 1] != FOOTER:      # false header, resync
                del buf[0]
                continue
            cnt = buf[1]
            if state["last"] is not None:
                state["lost"] += (cnt - state["last"] - 1) & 0xFF
            state["last"] = cnt
            rows.append(decode(buf[:PKT_LEN]) * UV)
            cnts.append(cnt)
            del buf[:PKT_LEN]

        if not rows:
            return
        x = np.array(rows)
        if state["zi"] is None:                  # start filters at the DC level
            state["zi"] = sosfilt_zi(sos)[:, :, None] * x[0]
        x, state["zi"] = sosfilt(sos, x, axis=0, zi=state["zi"])
        state["good"] += len(x)

        if out:
            t = time.time() - state["t0"]
            for c, r in zip(cnts, x):
                out.write(f"{t:.3f},{c}," + ",".join(f"{v:.3f}" for v in r) + "\n")

        n = min(len(x), WIN)
        data = np.roll(data, -n, axis=0)
        data[-n:] = x[-n:]
        for ch in range(NCH):
            curves[ch].setData(t_axis, data[:, ch])

        rate = state["good"] / max(time.time() - state["t0"], 1e-3)
        win.setWindowTitle(f"MindSpeak EEG  |  {port}  |  {rate:.0f} samples/s  |  lost {state['lost']}")

    timer = QtCore.QTimer()
    timer.timeout.connect(update)
    timer.start(30)                              # ~33 redraws per second
    try:
        app.exec()
    finally:
        ser.close()
        if out:
            out.close()


if __name__ == "__main__":
    main()
