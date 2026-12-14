#ifndef ROUTER_HPP
# define ROUTER_HPP

# include "../Headers.hpp"
# include "../Config/ConfigStructs.hpp"
# include "../Http/HttpRequest.hpp"
# include "../Utils/Utils.hpp"

// Resultado del routing: qué server y qué location atienden la petición,
// y qué hay que hacer con ella. No toca ficheros (eso es la fase 5).
struct Route
{
	const ServerConfig*		server;		// server elegido (nunca NULL tras route())
	const LocationConfig*	location;	// location elegida (NULL si ninguna encaja)
	int						status;		// 0 = seguir; si no, código a devolver (405, 413, 301, 302, 404...)
	std::string				redirectUrl;// para 301/302: valor de la cabecera Location
	
	std::string				path;		// URI normalizada, sin query: "/images/../a%20b.png?x=1" -> "/a b.png"
	std::string				diskPath;	// root + path: ruta real en disco

	PathType				type;		// tipo de lo que hay en diskPath (lo rellenará getPathType)

	std::string				indexDiskPath;		// fichero index elegido para un directorio

	Route() : server(NULL), location(NULL), status(0), type(PATH_NOT_FOUND) {}
};

// Subpaso 1: elegir server por la cabecera Host (sin :puerto, sin mayúsculas).
// Si ningún server_name coincide -> el primero (default).
const ServerConfig&		chooseServer(const std::vector<ServerConfig>& candidates,
									const std::string& hostHeader);

// Subpaso 2: location con el prefijo más largo que encaje con la URI.
// Como NGINX: prefijo de texto puro ("/images" también encaja con "/imagesXYZ").
// Recibe la ruta YA normalizada (normalizeUri: sin query, sin %XX, sin "..").
// Devuelve NULL si ninguna encaja.
const LocationConfig*	chooseLocation(const std::vector<LocationConfig>& locations, const std::string& uri);

// Subpaso 3: ¿está el método en los permitidos de la location? (si no -> 405)
bool					isMethodAllowed(const LocationConfig& location, const std::string& method);

// Subpaso 5: ¿supera el body el client_max_body_size de la location? (si sí -> 413)
bool					isBodyTooLarge(const LocationConfig& location, size_t bodySize);

// Auxiliar de normalizeUri: valor de un dígito hexadecimal (0-15); -1 si no lo es.
int						hexVal(char c);

// Auxiliar de normalizeUri: convierte los %XX en su byte. false si está mal formado o es %00.
bool					urlDecode(const std::string& in, std::string& out);

// Auxiliar de normalizeUri: parte la ruta en segmentos, quita "." y resuelve "..".
// false si un ".." intenta subir por encima de "/".
bool					resolveSegments(const std::string& path, std::vector<std::string>& stack);

// Subpaso 6b: normaliza la URI como NGINX, ANTES de elegir la location:
//   quita la query (?...) -> urlDecode -> junta "//" -> quita los "." -> resuelve los ".."
//   "/images/../a%20b.png?x=1" -> "/a b.png"
// Devuelve false si un ".." intenta subir por encima de "/" (path traversal) -> 400.
bool					normalizeUri(const std::string& uri, std::string& out);

// Subpaso 6a: ruta en disco = root (de la location o del server) + path (YA normalizado, sin query).
// Como "root" de NGINX: NO quita el prefijo de la location. Sin "//" si root acaba en '/'.
//   root "/data" + "/images/cat.png" -> "/data/images/cat.png"
std::string				buildDiskPath(std::string root, const std::string& path);

// Subpaso 4: aplica el return/redirección de la location sobre el Route.
bool					urlRedirection(const std::string& diskPath, const std::string& path, PathType& type);

int						handleDir(const LocationConfig& location, std::string& diskPath);


// Junta todos los subpasos en orden y rellena un Route.
// (El subpaso 4, return/redirección, se aplica aquí dentro con location->redirectCode).
Route					route(const std::vector<ServerConfig>& candidates, const HTTPRequest& request);

#endif
