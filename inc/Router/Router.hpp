#ifndef ROUTER_HPP
# define ROUTER_HPP

# include "../Headers.hpp"
# include "../Config/ConfigStructs.hpp"
# include "../Http/HttpRequest.hpp"

// Resultado del routing: qué server y qué location atienden la petición,
// y qué hay que hacer con ella. No toca ficheros (eso es la fase 5).
struct Route
{
	const ServerConfig*		server;		// server elegido (nunca NULL tras route())
	const LocationConfig*	location;	// location elegida (NULL si ninguna encaja)
	int						status;		// 0 = seguir; si no, código a devolver (405, 413, 301, 302, 404...)
	std::string				redirectUrl;// para 301/302: valor de la cabecera Location
	std::string				diskPath;	// root + URI: ruta real en disco

	Route() : server(NULL), location(NULL), status(0) {}
};

// Subpaso 1: elegir server por la cabecera Host (sin :puerto, sin mayúsculas).
// Si ningún server_name coincide -> el primero (default).
const ServerConfig&		chooseServer(const std::vector<ServerConfig>& candidates,
									const std::string& hostHeader);

// Subpaso 2: location con el prefijo más largo que encaje con la URI.
// Como NGINX: prefijo de texto puro ("/images" también encaja con "/imagesXYZ"). La query (?...) no cuenta.
// Devuelve NULL si ninguna encaja.
const LocationConfig*	chooseLocation(const std::vector<LocationConfig>& locations, const std::string& uri);

// Subpaso 3: ¿está el método en los permitidos de la location? (si no -> 405)
bool					isMethodAllowed(const LocationConfig& location, const std::string& method);

// Subpaso 5: ¿supera el body el client_max_body_size de la location? (si sí -> 413)
bool					isBodyTooLarge(const LocationConfig& location, size_t bodySize);

// Subpaso 6: construir la ruta en disco a partir de root + URI (sin la query "?...").
std::string				buildDiskPath(const LocationConfig& location, const std::string& uri);

// Junta todos los subpasos en orden y rellena un Route.
// (El subpaso 4, return/redirección, se aplica aquí dentro con location->redirectCode).
Route					route(const std::vector<ServerConfig>& candidates, const HTTPRequest& request);

#endif
