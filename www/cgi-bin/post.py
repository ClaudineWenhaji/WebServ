#!/usr/bin/python3
import os, sys, time

def respond(body, extra=""):
    sys.stdout.write("Content-Type: text/plain; charset=utf-8\r\n" + extra + "\r\n" + body + "\n")

length = int(os.environ.get("CONTENT_LENGTH") or "0")
body = sys.stdin.buffer.read(length)
respond("REQUEST_METHOD=" + os.environ.get("REQUEST_METHOD", "") + "\nOctets=" + str(len(body)) + "\nBody=" + body.decode("utf-8", errors="replace"))
