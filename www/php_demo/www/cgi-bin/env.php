<?php
header("Content-Type: text/plain; charset=UTF-8");
foreach (["REQUEST_METHOD","QUERY_STRING","SCRIPT_NAME","SCRIPT_FILENAME","CONTENT_LENGTH","CONTENT_TYPE","GATEWAY_INTERFACE","SERVER_PROTOCOL"] as $k) echo $k."=".($_SERVER[$k] ?? "")."\n";
