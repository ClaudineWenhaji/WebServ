#!/usr/bin/python3
import os, sys, time

def respond(body, extra=""):
    sys.stdout.write("Content-Type: text/plain; charset=utf-8\r\n" + extra + "\r\n" + body + "\n")

respond("Created by CGI", "Status: 201 Created\r\n")
