<?php
header('Content-Type: text/plain; charset=utf-8');
if (($_SERVER['QUERY_STRING'] ?? '') === 'status=201') http_response_code(201);
echo "LANG=PHP\n";
foreach (['REQUEST_METHOD','QUERY_STRING','CONTENT_LENGTH'] as $k) echo $k . '=' . (getenv($k) === false ? '' : getenv($k)) . "\n";
echo 'PID=' . getmypid() . "\n";
echo 'BODY=' . file_get_contents('php://input') . "\n";
