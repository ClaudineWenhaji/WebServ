#!/usr/bin/python3
import os, sys, time

def respond(body, extra=""):
    sys.stdout.write("Content-Type: text/plain; charset=utf-8\r\n" + extra + "\r\n" + body + "\n")

from pathlib import Path
respond("CWD=" + os.getcwd() + "\nFichier relatif=" + Path("demo-relative.txt").read_text().strip())
