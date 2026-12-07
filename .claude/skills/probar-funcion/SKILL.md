---
name: probar-funcion
description: Aísla una función de Webserv en testing/<nombre>.cpp con un main que recibe 1 argumento por terminal, la compila y deja el ejecutable listo para que el usuario la pruebe. Úsala cuando escriba /probar-funcion, o pida "aislar/probar una función" en un archivo aparte con su main.
---

# probar-funcion

Crea un banco de pruebas de una sola función, para que el usuario la pruebe a mano desde la terminal.

## Qué función
1. Si el usuario pasó un nombre como argumento, búscala en `src/` (Grep).
2. Si no, usa la función que tenga seleccionada en el IDE (`ide_selection`).
3. Si hay ambigüedad (varias con el mismo nombre), pregunta cuál.

## Qué hacer
1. Crea `testing/` en la raíz del proyecto si no existe (**fuera de `src/`**, para que el Makefile —que usa `find src`— no lo compile).
2. Crea `testing/<nombreFuncion>.cpp` con:
   - La función **copiada tal cual** (no modifiques el original en `src/`) y un comentario `// Copiada tal cual de <ruta original>`.
   - Los `#include` mínimos. Si depende de otras funciones/structs del proyecto, copia solo lo imprescindible o incluye el `.hpp` con ruta relativa (`../inc/...`); si arrastra demasiado, avisa al usuario.
   - Un `main` que reciba **un único argumento** (`argc != 2` → muestra el uso con un ejemplo y `return 1`), lo pase a la función e **imprima entrada, retorno y resultado** de forma legible. Si la función necesita varios parámetros, deriva el resto de ese único argumento de forma razonable y explícalo en el uso.
3. Compila **dentro de `testing/`** con las flags del proyecto:
   `c++ -Wall -Wextra -Werror -std=c++98 <nombre>.cpp -o <nombre>`
   Respeta C++98 (sin `auto`, `nullptr`, range-for, `std::to_string`, `>>` en plantillas).
4. Ejecútalo con 4-6 ejemplos representativos (casos normales y bordes) para comprobar que funciona; no hace falta enseñarlos todos.

## Cómo responder
- En **español**, breve.
- Indica los dos ficheros creados (`.cpp` y ejecutable) y cómo lanzarlo: `./<nombre> "<entrada>"`.
- Recuerda que la copia está duplicada: si cambia la original hay que volver a copiarla y recompilar.
- No hagas commits.
