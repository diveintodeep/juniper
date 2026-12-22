#!/usr/bin/env python3
"""fill_window.py WINDOW WIDTH HEIGHT: makes the windows inside an X window that size.

A terminal embedded in another program's window keeps its own starting size;
whoever embeds it has to resize it."""
import ctypes
import sys

window, width, height = (int(argument, 0) for argument in sys.argv[1:4])
x11 = ctypes.CDLL("libX11.so.6")
x11.XOpenDisplay.restype = ctypes.c_void_p
display = ctypes.c_void_p(x11.XOpenDisplay(None))
root, parent, count = ctypes.c_ulong(), ctypes.c_ulong(), ctypes.c_uint()
children = ctypes.POINTER(ctypes.c_ulong)()
x11.XQueryTree(display, ctypes.c_ulong(window), ctypes.byref(root), ctypes.byref(parent),
               ctypes.byref(children), ctypes.byref(count))
for child in children[: count.value]:
    x11.XMoveResizeWindow(display, ctypes.c_ulong(child), 0, 0, width, height)
x11.XCloseDisplay(display)
