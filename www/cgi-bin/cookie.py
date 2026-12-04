#!/usr/bin/python3
import os, sys, time

def respond(body, extra=""):
    sys.stdout.write("Content-Type: text/plain; charset=utf-8\r\n" + extra + "\r\n" + body + "\n")

respond("Cookie CGI", "Set-Cookie: webserv_demo=ok; Path=/; SameSite=Lax\r\n")
