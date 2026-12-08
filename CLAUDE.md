# CLAUDE.md — Webserv (42 Madrid)

Contexto para el próximo agente. **Léelo entero antes de tocar nada.**

---

## 1. Qué es el proyecto

Servidor HTTP/1.1 en **C++98**, al estilo NGINX, para el proyecto Webserv de 42 Madrid.
El autor es el usuario (login `elbrunis`). Lo está **aprendiendo**: lo tiene que entender y defender en una evaluación.

- Compilación: `make` → `c++ -Wall -Wextra -Werror -std=c++98`. El Makefile usa `find src -name '*.cpp'`, así que **los ficheros nuevos entran solos**.
- Ejecución: `./webserv [config]`. Sin argumento usa `config/default.conf`.
- Las reglas del subject están resumidas en `rules.md`. Las críticas son:
  - **Un único `poll()`** para todo el I/O (incluidos los sockets de escucha y, más adelante, los pipes del CGI).
  - **Nunca** hacer `read/recv/write/send` sobre un socket o pipe sin que `poll` lo haya marcado listo → nota 0.
  - **Prohibido mirar `errno`** después de `read/write/recv/send`. Después de `strtoul` sí se puede.
  - El servidor **no debe caerse nunca**: nada de `throw` en tiempo de ejecución por fallos de un cliente.
  - Las funciones externas están en una lista cerrada (en `rules.md`). Ojo: `inet_addr` e `inet_pton` **no** están; para convertir el host se usa `getaddrinfo`.
  - `fork` solo para CGI.

### C++98: lo que NO se puede usar
`nullptr` (usa `NULL`), `auto`, range-for, `std::to_string` (usa `to_string_size()` de `Utils`), `map.at()` (usa `find`), `>>` en plantillas anidadas (escribe `> >`), `stoi`/`stoul` (usa `strtol`/`strtoul`), inicialización con `{}`.

---

## 2. Cómo quiere trabajar el usuario (IMPORTANTE)

- **Habla en español**, con explicaciones claras. Es estudiante: el objetivo es que **aprenda**, no solo que funcione.
- **Bugs:** de uno en uno. Explica el problema (qué pasa, un ejemplo concreto y por qué es grave), propón el diff y **no edites hasta que acepte**. A veces lo aplica él y otras dice "aplícalo tú".
- **Features:** paso a paso, **un subpaso cada vez**. Explica qué hay que hacer y dónde. Muchas veces escribe él el código y te pide que lo revises. Otras dice "hazlo tú y explícamelo mientras" → entonces implementa y explica cada parte.
- **Cuando diga que ya ha escrito algo, revísalo leyendo el fichero y compilando.** Se le cuelan errores típicos: `;` detrás de un `if`, `=` en vez de `==`, la condición de un `for` al revés, olvidar `const`, `>>` sin espacio. Explica cada fallo: qué ocurre y por qué.
- **No te pongas a pulir bugs menores**: quiere avanzar en las fases. Los bugs no urgentes se arreglan cuando se toca esa zona.
- **Imitar a NGINX** lo máximo posible. Si NGINX y el RFC no coinciden, **gana NGINX** (en la defensa comparan con NGINX).
- **NGINX está instalado** (`/usr/sbin/nginx`). Para comprobar comportamientos, lanza uno privado en un puerto alto:
  ```bash
  D=<scratchpad>/ngx; mkdir -p $D/logs
  # nginx.conf con: pid $D/nginx.pid; error_log $D/logs/err.log; daemon on; events {} http { access_log off; client_body_temp_path $D; server { listen 18080; ... } }
  nginx -p $D -c $D/nginx.conf; ...pruebas con curl/nc...; kill $(cat $D/nginx.pid)
  ```
- **Pruebas de webserv:** usa configs copiadas con **puertos altos (18080, 19000)** y mata solo tu propio proceso (`./webserv conf & P=$!; ...; kill $P`). **Nunca `pkill webserv`** ni uses el 8080: puede que el usuario tenga su servidor ahí.
- No hagas commits si no te lo pide.
- **Limpieza tras compilar/probar:** siempre que termines de compilar o de probar algo, ejecuta `make clean` (borra `obj/` y deja el ejecutable `webserv`). Nunca `fclean`.

---

## 3. Arquitectura actual

```
main.cpp        → ConfigParser::parse(path) → vector<ServerConfig> → Server(configs).run()

Server          (inc/Server.hpp, src/Server.cpp)
  listeners     map<int fd_escucha, vector<ServerConfig> >  — UN socket por host:port; detrás, los server
                blocks de ese host:port en el orden del fichero (el [0] es el default, como en NGINX)
  fds           vector<pollfd>  — sockets de escucha + clientes (un único poll)
  clients       map<int fd, Client>
  run()         bucle de poll: isListener → accept_new_client(listenFd);
                POLLIN → read_client; POLLOUT → write_client; POLLERR|POLLHUP|POLLNVAL → close_client
  read_client   recv → parser.feed() → cuando termina: route() → monta la respuesta → events = POLLOUT
  write_client  send parcial (bitesent); al terminar o si falla → close_client (Connection: close)

Client          (inc/Client.hpp)  listenFd, writebuffer, bitesent, headersComplete, parser, response
RequestParser   (inc/Http/HttpParser.hpp, src/Http/HttpParser*.cpp)
                máquina de estados incremental: REQUEST_LINE → HEADERS → CONTENT_LENGTH | CHUNK_SIZE/DATA/TRAILER → DONE | ERROR
                feed(), statusCode() (0 = ok), getRequest() → const HTTPRequest&
HTTPRequest     struct: method, uri, version, headers (claves en minúsculas), body
HTTPResponse    setCode, setHeader (reemplaza), addToBody, toStr() (Content-Length automático)
ConfigParser    (src/Config/) tokenize + parse + applyInheritance (la location hereda root/index/maxBody;
                methods por defecto = solo GET) + validate. Funciona: acepta config/corret/* y rechaza config/incorret/*
Router          (inc/Router/Router.hpp, src/Router/Router.cpp) — FASE 4 TERMINADA. route() → Route{server, location, status,
                redirectUrl, path (URI normalizada), diskPath (root + path)}. No toca ficheros (eso es la fase 5)
Utils           to_lower, trim, to_string_size
```

Ficheros vacíos (para fases futuras): `Cgi/CgiHandler.*`, `Utils/Logger.*`, `src/Client.cpp`, `inc/Http/HttpParserState.hpp`.
Hay recursos de prueba en `www/` (index, error_pages 403/404/413/500), `cgi-bin/` (hello.py, form.php) y `tests/`.

---

## 4. Lo que ya está hecho (historial de esta etapa)

**Fases 1–3:** sockets + poll, parser de peticiones y parser de config. ✅

**Bugs corregidos** (commit `a7a43c1`):
1. `write_client`: el `i--` solo se hace si se borra el fd (antes había `send` en bucle sin pasar por poll); si `send` devuelve ≤ 0 se cierra.
2. `accept`: comprobar `< 0` → `return` (sin `throw`); si `fcntl` falla, cerrar.
3. `_need` pasa de `int` a `size_t` (desbordaba con Content-Length ≥ 2³²). La comprobación del chunked queda reordenada: `_need > MAX_BODY_SIZE - body.size()`.
4. `POLLERR/POLLHUP/POLLNVAL` → `close_client` (helper nuevo); comprobar el retorno de `poll` (`< 0` → `continue`).
5–8. `HTTPResponse`: `": "` entre nombre y valor, quitado el `host:` de la respuesta, `Content-Length` automático, `Connection: close`, añadidos 302/408/414/504 en `reason()`, `setHeader` reemplaza.
9. Método con caracteres inválidos (no `A-Z _ -`) → 400; método desconocido (`PUT`, `FOO`) → 405 (comprobado con NGINX).

**Integración de la config en el Server** (commit `a7a43c1`): `getRequest()`, `Client::listenFd` y su constructor, `Server(configs)`, varios sockets de escucha agrupados por `host:port` (mapa local `opened` en el constructor), `isListener`, `close` antes de cada `throw` en `setupSocket`.

**Fase 4, subpasos 1–4** (commit `2cbe6c1`):
1. `chooseServer`: quita el `:puerto` del Host, compara con `to_lower` contra `serverNames`; si nada coincide → `candidates[0]`. ✅ probado
2. `chooseLocation(locations, uri)`: quita la `?query` y elige el **prefijo de texto puro** más largo (como NGINX: `/images` también encaja con `/imagesXYZ`). Si no encaja ninguna → `NULL`. ✅ probado, idéntico a NGINX
3. `isMethodAllowed` → `methods.count()`. En `route()`: si `location == NULL` → 404; si el método no está permitido → **405**, y esto se comprueba **antes** que el return (NGINX hace lo mismo). ✅
4. Si `redirectCode != 0` → `status` = ese código y `redirectUrl`; `read_client` añade la cabecera `Location`. ✅ probado (301/302)

La traza de debug `[route] ...` (`std::cerr`) se **quitó** al terminar la fase 4. Si hace falta, ponerla detrás de una variable de entorno (`WEBSERV_DEBUG`), no fija.

---

## 5. DÓNDE ESTAMOS AHORA → Fase 5, subpaso 1 (GET estático: `Content-Type` por extensión)

**Fase 4 TERMINADA, probada y commiteada** (`2cbe6c1`). Resumen de lo que hay (para no rehacerlo):
- `route(candidates, request)` en `src/Router/Router.cpp` devuelve un `Route`: server (por Host), `path` (URI normalizada), location (prefijo más largo), `status` (400/404/405/301/302…, 0 = seguir), `redirectUrl`, `diskPath`.
- Orden dentro de `route()`: server → `normalizeUri` (400 si `..` sube por encima de `/`, `%` mal formado o `%00`) → `chooseLocation` (404 si NULL) → método (405, **antes** del return) → return/redirección → `buildDiskPath`.
- `normalizeUri` imita a NGINX (comprobado): quita `?query`, `%XX` → byte (`%2F` → `/`), junta `//`, quita `.`, resuelve `..` con una pila, **conserva la barra final** (`/a/b/` → `/a/b/`; `/a/b/..` → `/a/`). `urlDecode` y `resolveSegments` son `static` del .cpp.
- `buildDiskPath` = `root` (sin `/` finales) + `path`; NO quita el prefijo de la location (`root /data/` + `/images/cat.png` → `/data/images/cat.png`).
- `client_max_body_size` → 413 al instante con Content-Length; `0` = sin límite; el límite se hereda (usar `maxBody == 0`, **no** `hasMaxBody`). Chunked: `parser.setMaxBody()`.
- `read_client` (`src/Server.cpp`): momento A = cuando `parser.isHeadersProces()` y sin error y `!c.routed` → `route()` una sola vez (`Client::route`, `Client::routed`); si `route.status != 0` → `response_request(c, status, i)` ya, sin leer el body (añade `Location` si hay redirección). Momento B = parser DONE.
- Ahora mismo, cuando `route.status == 0` la respuesta es un **200 vacío de relleno**: la fase 5 es sustituir eso por servir el contenido de `route.diskPath`.

**Siguiente paso (fase 5, subpaso 1):** tabla de MIME types por extensión y función `getMimeType(path)` (probablemente en `Utils`), con valor por defecto `application/octet-stream` como NGINX. Después: GET de fichero (`stat`/`open`/`read`), directorios (index/autoindex), páginas de error. Comprobar siempre contra NGINX (cabecera `Content-Type`, 404 vs 403, redirección `/dir` → `/dir/` con 301, etc.).

---

## 6. Hoja de ruta restante

**Fase 4 — Routing** ✅ *(terminada)*
- [x] 1 server por Host · [x] 2 location por prefijo · [x] 3 método → 405 · [x] 4 return → 301/302
- [x] 5 client_max_body_size → 413
- [x] 6b urlDecode + normalizeUri (path traversal → 400) · [x] 6a buildDiskPath · [x] debug quitado

**Fase 5 — Respuestas y GET estático**
- [ ] `Content-Type` por extensión (tabla de MIME types)
- [ ] GET de fichero: `stat`/`open`/`read` (los ficheros regulares no necesitan pasar por poll) → 404 si no existe, 403 si no hay permisos
- [ ] Directorio: servir el `index`; si no hay y `autoindex on` → listado HTML (`opendir`/`readdir`)
- [ ] Páginas de error: `error_page` de la config, y si no hay, una por defecto generada (hay ficheros en `www/error_pages/`)
- [ ] Hecha cuando: el navegador carga una web estática (HTML, CSS, imágenes) y los errores muestran su página

**Fase 6 — POST y uploads**
- [ ] El body ya se lee de forma incremental (Content-Length y chunked ya des-chunkeado en el parser)
- [ ] Guardar en `upload_store`; `multipart/form-data` (`curl -F` y formulario HTML) → 201
- [ ] Hecha cuando: `curl -F`, formulario y body chunked funcionan

**Fase 7 — DELETE**
- [ ] Borrar → 204 (comprobar qué hace NGINX); 404 si no existe, 403 si no hay permiso o es un directorio; respetar `methods`

**Fase 8 — CGI** (la más dura)
- [ ] Detectar por extensión (`cgi .py /usr/bin/python3` en la location)
- [ ] `fork` + `execve` + `pipe` + `dup2`; entorno: REQUEST_METHOD, QUERY_STRING, CONTENT_LENGTH, CONTENT_TYPE, SCRIPT_FILENAME, PATH_INFO, SERVER_PROTOCOL…
- [ ] Body por stdin (des-chunkeado), leer stdout; **los pipes van en el mismo poll**, nada bloqueante
- [ ] Parsear las cabeceras del CGI; timeout → 504 + `kill`; `waitpid`
- [ ] Ojo: con señales, `poll` puede devolver -1 (ya está tratado con `continue`)

**Fase 9 — Robustez**
- [ ] Timeouts de cliente (408) y keep-alive (reiniciar el parser, guardar lo que sobre en `_buff`)
- [ ] Lingering close; desconexiones a mitad de petición
- [ ] Host del `listen` con `getaddrinfo` (ahora mismo `setupSocket` usa `INADDR_ANY` e **ignora el host**: `listen 127.0.0.1:9000` escucha en `0.0.0.0:9000`)
- [ ] `siege -b` ~100 %, valgrind sin leaks, sin fds de más (`ls -l /proc/<pid>/fd`)

**Fase 10 — Tests y defensa**
- [ ] Script que compare webserv con NGINX (misma config, puertos altos)
- [ ] telnet/nc con peticiones malformadas, `curl -v`; configs de ejemplo
- [ ] README: ahora mismo describe como hechas cosas que todavía no existen (CGI, uploads, timeouts…). Hay que ajustarlo. La primera línea en cursiva es obligatoria.

---

## 7. Bugs menores conocidos (no urgentes: arreglar al tocar esa zona)

- Tamaño de chunk con extensión (`5;foo=bar`) → ahora da 400; es HTTP válido.
- Config: `listen` tiene que ser la **primera** directiva del server (NGINX lo acepta en cualquier posición); no se comprueba que el código de `return` sea 301/302/303/307/308; si no hay `root` ni en el server ni en la location, queda vacío sin error; `error_page` solo acepta un código por línea.
- El parser no se reinicia después de DONE (hará falta para keep-alive, fase 9).
- `.gitignore` no existe: `obj/` y `webserv` aparecen como untracked.
- `HttpParser.hpp:11` tiene el comentario "Pendiente: da error al inicializarlo", que ya no aplica (el orden de inicialización es correcto).
