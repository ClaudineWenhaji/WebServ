<?php
header("Content-Type: text/plain; charset=UTF-8");
echo "Body=".file_get_contents("php://input")."\n";
