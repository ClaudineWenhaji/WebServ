Dans le vrai nginx, voici comment se répartissent les directives utiles pour webserv :

| Directive | `server` | `location` | Rôle |
|---|:-:|:-:|---|
| `listen` | ✓ | | Couple host:port |
| `server_name` | ✓ | | Noms du serveur |
| `root` | ✓ | ✓ | Répertoire racine |
| `index` | ✓ | ✓ | Fichier par défaut d'un dossier |
| `autoindex` | ✓ | ✓ | Listing de répertoire |
| `client_max_body_size` | ✓ | ✓ | Taille max du body |
| `error_page` | ✓ | ✓ | Pages d'erreur personnalisées |
| `return` | ✓ | ✓ | Redirection |
| `limit_except` (ou `allow_methods`) | | ✓ | Méthodes acceptées |
| CGI (`fastcgi_pass` ou `cgi_extension`) | | ✓ | Exécution de scripts |
| Upload (`upload_store`...) | | ✓ | Dossier d'enregistrement |

Les directives des deux colonnes sont celles concernées par l'**héritage** : le serveur donne une valeur par défaut, et la location peut la redéfinir.

## Ce que ça veut dire pour toi

Comme tu définis ton propre format, tu n'es pas obligé de tout reprendre. Un découpage raisonnable pour webserv :

- **Serveur uniquement** : `listen`, `server_name`.
- **Les deux, avec héritage** : `root`, `index`, `autoindex`, `client_max_body_size`. Ce sont les plus utiles à hériter.
- **Location uniquement** : méthodes autorisées, redirection, CGI, upload.

Deux cas méritent réflexion :
- **`error_page`** : l'autoriser dans les locations oblige à fusionner deux `map` (celle du serveur et celle de la location). Le garder uniquement au niveau serveur simplifie beaucoup, et suffit pour le sujet.
- **`return`** : au niveau serveur, il redirige tout le site. C'est rarement utile pour webserv, tu peux le réserver aux locations.

Seules les directives de la catégorie « les deux » posent le problème du « pas précisé » dont on parlait. Avec ce découpage, ça ne concerne que **quatre champs**, ce qui rend la question beaucoup plus simple à régler.
