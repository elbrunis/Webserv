#include "../../inc/Router/Router.hpp"
#include "../../inc/Utils/Utils.hpp"

// Los (void)param; y los return de relleno solo están para que compile con -Werror.
// Bórralos cuando escribas cada función.

/* ************************************************************************** */
/*  Subpaso 1: elegir el server                                               */
/* ************************************************************************** */
const ServerConfig&	chooseServer(const std::vector<ServerConfig>& candidates,
								const std::string& hostHeader)
{
	size_t pos = hostHeader.find(":");
	std::string host = to_lower(hostHeader.substr(0, pos));	// "Ejemplo.com:8080" -> "ejemplo.com"

	for (std::vector<ServerConfig>::const_iterator it = candidates.begin();
												it != candidates.end(); ++it)
	{
		for (std::vector<std::string>::const_iterator srv_name = it->serverNames.begin();
											srv_name != it->serverNames.end(); ++srv_name)
		{
			if (to_lower(*srv_name) == host)	// los dominios no distinguen mayúsculas
				return *it;
		}
	}
	return (candidates[0]);
}

/* ************************************************************************** */
/*  Subpaso 2: elegir la location (prefijo más largo)                         */
/* ************************************************************************** */
const LocationConfig*	chooseLocation(const std::vector<LocationConfig>& locations, const std::string& uri)
{
	const LocationConfig *beast = NULL;
	size_t has = uri.find("?");
	std::string path;

	if (has != std::string::npos)
		path = uri.substr(0, has);
	else
		path = uri;
	for (size_t i = 0; i < locations.size(); i++)
	{
		if (path.compare(0, locations[i].path.size(), locations[i].path) != 0)
			continue;
		if (beast == NULL || beast->path.size() < locations[i].path.size())
			beast = &locations[i];
	}
	return (beast);
}

/* ************************************************************************** */
/*  Subpaso 3: método permitido                                               */
/* ************************************************************************** */
bool	isMethodAllowed(const LocationConfig& location, const std::string& method)
{
	// methods es un std::set: count() devuelve 1 si el método está, 0 si no
	return (location.methods.count(method) != 0);
}

/* ************************************************************************** */
/*  Subpaso 5: tamaño del body                                                */
/* ************************************************************************** */
bool	isBodyTooLarge(const LocationConfig& location, size_t bodySize)
{
	// 0 = sin límite (como client_max_body_size 0 en NGINX).
	// OJO: no usar hasMaxBody aquí; las locations que heredan el límite del server
	// tienen hasMaxBody = false pero maxBody relleno (applyInheritance).
	if (location.maxBody == 0)
		return (false);
	return (bodySize > location.maxBody);
}

/* ************************************************************************** */
/*  Subpaso 6: ruta en disco                                                  */
/* ************************************************************************** */
std::string	buildDiskPath(const LocationConfig& location, const std::string& uri)
{
	(void)location;
	(void)uri;
	// TODO
	return ("");
}

/* ************************************************************************** */
/*  Todo junto                                                                */
/* ************************************************************************** */
Route	route(const std::vector<ServerConfig>& candidates, const HTTPRequest& request)
{
	Route	r;

	// 1. server: por la cabecera Host (el parser garantiza que existe, pero por si acaso)
	std::map<std::string, std::string>::const_iterator host = request.headers.find("host");
	if (host != request.headers.end())
		r.server = &chooseServer(candidates, host->second);
	else
		r.server = &chooseServer(candidates, "");
	
	// 2. location: prefijo más largo
	r.location = chooseLocation(r.server->locations, request.uri);
	if (r.location == NULL)		// ninguna encaja (el server no tiene "location /")
	{
		r.status = 404;
		return (r);
	}

	// 3. método: va ANTES que el return (NGINX rechaza el método aunque haya redirección)
	if (!isMethodAllowed(*r.location, request.method))
	{
		r.status = 405;
		return (r);
	}

	// 4. return / redirección: la location no sirve nada, solo redirige
	if (r.location->redirectCode != 0)
	{
		r.status = r.location->redirectCode;
		r.redirectUrl = r.location->redirectUrl;
		return (r);
	}

	// TODO: 5 body -> 6 ruta
	return (r);
}
