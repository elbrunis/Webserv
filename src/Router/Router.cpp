#include "Router/Router.hpp"
#include "Utils/Utils.hpp"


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
	const LocationConfig *best  = NULL;

	for (size_t i = 0; i < locations.size(); i++)
	{
		if (uri.compare(0, locations[i].path.size(), locations[i].path) != 0)
			continue;
		if (best == NULL || best->path.size() < locations[i].path.size())
			best = &locations[i];
	}
	return (best);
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

	// 6b. normalizar la URI ANTES de elegir location (como NGINX).
	// Va después del server para que r.server nunca sea NULL (el Server lo imprime).
	if (!normalizeUri(request.uri, r.path))
	{
		r.status = 400;
		return (r);
	}

	// 2. location: prefijo más largo (sobre la URI ya normalizada)
	r.location = chooseLocation(r.server->locations, r.path);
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
	
	// 6a. ruta en disco
	r.diskPath = buildDiskPath(r.location->root, r.path);

	if (urlRedirection(r.diskPath, r.path, r.type))
	{
		r.status = 301;
		r.redirectUrl = urlEncode(r.path) + "/";	// r.path viene decodificada: hay que volver a codificar

		size_t q = request.uri.find('?');			// la query original, tal como la mandó el cliente
		if (q != std::string::npos)
			r.redirectUrl += request.uri.substr(q);

		if (host != request.headers.end())			// URL absoluta como NGINX (Host ya trae el puerto)
			r.redirectUrl = "http://" + host->second + r.redirectUrl;
		return (r);
	}
	if (r.type == PATH_DIR)
		r.indexDiskPath = r.diskPath + r.location->index; 

	return (r);
}
