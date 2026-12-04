<?php
header("Content-Type: text/plain; charset=UTF-8");
header('Content-Type: text/html; charset=UTF-8'); echo '<form method="post"><input name="nom"><button>Envoyer</button></form>'; if(isset($_POST['nom'])) echo 'Bonjour '.htmlspecialchars($_POST['nom'], ENT_QUOTES, 'UTF-8');
