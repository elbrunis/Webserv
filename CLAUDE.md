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
Router          (inc/Router/Router.hpp, src/Router/Router.cpp) — FASE 4, a medias (ver §5)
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

**Fase 4, subpasos 1–4** (SIN COMMIT: `src/Router/`, `inc/Router/`, cambios en `Server.cpp`, `config/default.conf`):
1. `chooseServer`: quita el `:puerto` del Host, compara con `to_lower` contra `serverNames`; si nada coincide → `candidates[0]`. ✅ probado
2. `chooseLocation(locations, uri)`: quita la `?query` y elige el **prefijo de texto puro** más largo (como NGINX: `/images` también encaja con `/imagesXYZ`). Si no encaja ninguna → `NULL`. ✅ probado, idéntico a NGINX
3. `isMethodAllowed` → `methods.count()`. En `route()`: si `location == NULL` → 404; si el método no está permitido → **405**, y esto se comprueba **antes** que el return (NGINX hace lo mismo). ✅
4. Si `redirectCode != 0` → `status` = ese código y `redirectUrl`; `read_client` añade la cabecera `Location`. ✅ probado (301/302)

`read_client` tiene un `std::cerr << "[route] ..."` de DEBUG que imprime server, location, URI y status (temporal, para la fase 4).

---

## 5. DÓNDE ESTAMOS AHORA → Fase 4, subpaso 6 (normalizar la URI + ruta en disco)

**Subpaso 5 HECHO y probado** (413 al instante con Content-Length, límite heredado, `0` = sin límite, chunked en varios envíos → 413, 405 sin leer el body). Implementación: `isBodyTooLarge` (0 = sin límite; NO usar `hasMaxBody`), `RequestParser::isHeadersProces()` / `setMaxBody()` / `_maxBody` (con protección contra la vuelta del `size_t` en `processChunkSize`), `Client::route` / `routed`, `Server::response_request()`, y `read_client` con los momentos A y B. Las constantes de `Headers.hpp` se movieron **antes** de los includes del proyecto (había un include circular).

**Subpaso 6: el esqueleto está preparado y el USUARIO escribe la lógica** de tres funciones de `src/Router/Router.cpp` (ahora tienen rellenos provisionales; ya están conectadas en `route()` y `Route::path` existe):
- `urlDecode(in, out)`: `%XX` → byte; `false` si el `%` está mal formado → 400.
- `normalizeUri(uri, out)`: quita la query → urlDecode → junta `//` → quita `.` → resuelve `..` con una pila de segmentos; `false` si sube por encima de `/` → 400. Se llama en `route()` **después** de elegir el server (para que `r.server` nunca sea NULL) y **antes** de `chooseLocation`.
- `buildDiskPath(location, path)`: `root` + path, sin `//`, sin quitar el prefijo de la location.

Lo que hace NGINX (comprobado con root `/srv/www`, location `/images` con root `/data`): `/images/cat.png` → `/data/images/cat.png`; root `/data/` + `/barra/a.png` → `/data/barra/a.png`; se quita `?x=1`; `//` → `/`; `%20` → espacio; `/images/../secret.txt` → `/srv/www/secret.txt` (location `/`); `/../../etc/passwd` → **400**.

---

### Diseño del subpaso 5 (ya implementado, como referencia)

**Qué hace NGINX (comprobado):** responde 413 **en cuanto lee las cabeceras**, si el `Content-Length` supera el límite, sin leer el body. Con los demás errores (404, 405…) también responde sin leer el body. `client_max_body_size 0` = sin límite.

**Problema actual:** el router solo se ejecuta cuando el parser llega a DONE (con el body entero en memoria), y el parser usa la constante global `MAX_BODY_SIZE` (10 MB) en lugar del límite de la location.

**Diseño acordado (rutear entre las cabeceras y el body):**
1. `RequestParser`: `bool headersDone() const` (flag que se pone en `startBody()`), `void setMaxBody(size_t)` y un miembro `_maxBody` (inicializado a `MAX_BODY_SIZE`) que sustituye a `MAX_BODY_SIZE` en `processChunkSize`.
2. `Client`: guardar `Route route;` y `bool routed;` (a `false` en el constructor). Ahora `read_client` se llama varias veces por petición. Necesita incluir `Router/Router.hpp`.
3. `isBodyTooLarge(loc, size)`: `loc.maxBody != 0 && size > loc.maxBody`.
4. `read_client` en dos momentos:
   - **A** (después de cada `feed`): si `headersDone()` y `statusCode() == 0` y `!routed` → `route()`, `routed = true`. Si hay `content-length` y `isBodyTooLarge` → 413. Si hay cualquier status de error → responder **ya**. Si no → `parser.setMaxBody(location->maxBody)`.
   - **B** (parser DONE): comprobación final `isBodyTooLarge(body.size())` (para chunked) y montar la respuesta.
   - Pendiente para la fase 9: "lingering close" (cerrar con body sin leer puede provocar un RST). No se hace ahora.

**Después: subpaso 6, `buildDiskPath`** = `location.root` + URI sin la query → `r.diskPath`. Es el caso típico de NGINX con `root`, que **no** quita el prefijo de la location (`root /var/www` + `/images/a.png` → `/var/www/images/a.png`). Cuidado con las barras dobles. Comprobar con NGINX. Imprimirlo en el debug → **fase 4 terminada** ("server X, location Y, ruta Z").

---

## 6. Hoja de ruta restante

**Fase 4 — Routing** *(en curso)*
- [x] 1 server por Host · [x] 2 location por prefijo · [x] 3 método → 405 · [x] 4 return → 301/302
- [x] 5 client_max_body_size → 413
- [ ] 6b urlDecode + normalizeUri (seguridad: path traversal → 400) — el usuario escribe la lógica
- [ ] 6a buildDiskPath root + path — el usuario escribe la lógica
- [ ] quitar o condicionar el `std::cerr` de debug al terminar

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
