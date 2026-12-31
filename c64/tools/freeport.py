#!/usr/bin/env python3
"""freeport.py - a TCP port on 127.0.0.1 that no one listens on (the
system's pick), for a VICE's remote monitor (tools/vice*.sh).

Each VICE gets a port of its own: a VICE started while another still
holds its port runs without a monitor, silently, and a check then talks
to the old one (exiting) or to none.

usage: tools/freeport.py
"""
import socket

s = socket.socket()
s.bind(("127.0.0.1", 0))
print(s.getsockname()[1])
s.close()
