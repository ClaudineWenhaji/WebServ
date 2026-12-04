#!/usr/bin/python3
import os, sys, time

def respond(body, extra=""):
    sys.stdout.write("Content-Type: text/plain; charset=utf-8\r\n" + extra + "\r\n" + body + "\n")

from urllib.parse import parse_qs
query = os.environ.get("QUERY_STRING", "")
respond("QUERY_STRING=" + query + "\nNom=" + parse_qs(query).get("nom", [""])[0])
