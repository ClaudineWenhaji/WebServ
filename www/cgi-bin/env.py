#!/usr/bin/python3
import os, sys, time

def respond(body, extra=""):
    sys.stdout.write("Content-Type: text/plain; charset=utf-8\r\n" + extra + "\r\n" + body + "\n")

keys = ("REQUEST_METHOD", "QUERY_STRING", "CONTENT_LENGTH", "CONTENT_TYPE", "SCRIPT_NAME", "SERVER_PROTOCOL", "SERVER_NAME", "SERVER_PORT", "GATEWAY_INTERFACE", "PATH_INFO", "HTTP_HOST")
respond("\n".join(k + "=" + os.environ.get(k, "") for k in keys))
