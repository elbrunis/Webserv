#ifndef UTILS_HPP
# define UTILS_HPP

# include "../Headers.hpp"

std::string	to_lower(std::string s);

std::string	trim(const std::string& s);

std::string	to_string_size(size_t n);

// Content-Type según la extensión de la ruta (sin distinguir mayúsculas).
// Extensión desconocida o sin extensión -> "application/octet-stream" (como NGINX).
std::string	getMimeType(const std::string& path);

// Qué hay en disco en una ruta (resultado de getPathType)
enum PathType
{
	PATH_NOT_FOUND,		// no existe (o un tramo de la ruta es un fichero) -> 404
	PATH_FORBIDDEN,		// no se puede llegar hasta ella por falta de permisos -> 403
	PATH_FILE,			// fichero regular
	PATH_DIR,			// directorio
	PATH_OTHER,			// socket, fifo, dispositivo... (no se sirve como fichero)
	PATH_ERROR			// cualquier otro fallo de stat -> 500
};

// stat() sobre la ruta y lo traduce a un PathType. No lee el fichero.
PathType	getPathType(const std::string& path);

// true si diskPath + name es un directorio
bool	is_dir(const std::string& diskPath, const std::string& name);

int	read_file(std::string& response, const char *diskPath);

// Para los href: todo lo que no sea letra, número o "-._~/" pasa a %XX.
std::string	urlEncode(const std::string& s);

// Para el texto visible de un HTML: < > & " pasan a entidades.
std::string	htmlEscape(const std::string& s);

#endif