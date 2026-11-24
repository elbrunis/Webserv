#include "../../inc/Router/Router.hpp"
#include "../../inc/Utils/Utils.hpp"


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

	for (size_t i = 0; i < locations.size(); i++)
	{
		if (uri.compare(0, locations[i].path.size(), locations[i].path) != 0)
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
static int	hexVal(char c)
{
	if (c >= '0' && c <= '9')
		return (c - '0');
	if (c >= 'a' && c <= 'f')
		return (c - 'a' + 10);
	if (c >= 'A' && c <= 'F')
		return (c - 'A' + 10);
	return (-1);
}
/* ************************************************************************** */
/*  Subpaso 6b: decodificar %XX                                               */
/* ************************************************************************** */
static bool	urlDecode(const std::string& in, std::string& out)
{
	for (size_t i = 0; i < in.size(); i++)
	{
		if (in[i] == '%')
		{
			if (i + 2 >= in.size())
				return (false);
			int	hi = hexVal(in[i + 1]);
			int	lo = hexVal(in[i + 2]);
			if (hi < 0 || lo < 0)
				return (false);

			int	val = hi * 16 + lo;
			if (val == 0)		// %00: byte nulo -> NGINX da 400. (%2F sí se acepta: NGINX lo convierte en '/')
				return (false);
			out.push_back(static_cast<char>(val));
			i += 2;
		}
		else
			out.push_back(in[i]);

	}
	return (true);
}
static bool resolveSegments(const std::string& path, std::vector<std::string>& stack)
{
	std::string seg;

	for (size_t i = 0; i < path.size(); i++)
	{
		while (i < path.size() && path[i] == '/')
			i++;
		if (i >= path.size())
			break;
		while (i < path.size() && path[i] != '/')
		{
			seg.push_back(path[i]);
			i++;
		}
		if (seg == ".")
		{
			seg.clear();
			continue;
		}
		else if (seg == "..")
		{
			if (stack.empty())
				return (false);
			stack.pop_back();
		}
		else if (!seg.empty())
			stack.push_back(seg);

		seg.clear();
	}
	return (true);
}
/* ************************************************************************** */
/*  Subpaso 6b: normalizar la URI                                             */
/* ************************************************************************** */
bool	normalizeUri(const std::string& uri, std::string& out)
{
	std::string					path = uri.substr(0, uri.find('?'));	// 1. quitar la query (npos = toda la uri)
	std::string					decoded;
	std::vector<std::string>	stack;

	if (!urlDecode(path, decoded))				// 2. %XX -> byte (a OTRO string: in y out no pueden ser el mismo)
		return (false);
	if (!resolveSegments(decoded, stack))		// 3. quitar //, ., y resolver ..
		return (false);

	// 4. reconstruir la ruta desde la pila: cada segmento con su '/' delante
	out.clear();
	for (size_t i = 0; i < stack.size(); i++)
		out += "/" + stack[i];
	if (out.empty())
		out = "/";
	else
	{
		// NGINX conserva la barra final: "/a/b/" -> "/a/b/", y también si acaba en "/." o "/.." ("/a/b/.." -> "/a/")
		size_t n = decoded.size();
		if (decoded[n - 1] == '/'
			|| (n >= 2 && decoded.compare(n - 2, 2, "/.") == 0)
			|| (n >= 3 && decoded.compare(n - 3, 3, "/..") == 0))
			out += "/";
	}
	return (true);
}

/* ************************************************************************** */
/*  Subpaso 6a: ruta en disco                                                 */
/* ************************************************************************** */
std::string	buildDiskPath(const LocationConfig& location, const std::string& path)
{
	std::string	root = location.root;

	// "root /data/" + "/a.png" no puede dar "/data//a.png": quitamos las '/' finales del root
	// (path ya empieza por '/'). El prefijo de la location NO se quita, como en NGINX.
	while (!root.empty() && root[root.size() - 1] == '/')
		root.erase(root.size() - 1);
	return (root + path);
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

	// (5. el tamaño del body lo comprueba el Server: necesita el Content-Length / el body real)

	// 6a. ruta en disco
	r.diskPath = buildDiskPath(*r.location, r.path);
	return (r);
}
