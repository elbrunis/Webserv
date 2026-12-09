#include "Headers.hpp"
#include "Server.hpp"
#include "Client.hpp"
#include "Router/Router.hpp"
#include "Utils/Utils.hpp"
#include <cstdlib>

// hay q pulir esta funcion
int	Server::prepare_response(Client& c, int code)
{
	if (code != 200 || c.parser.getRequest().method != "GET")
		return (0); // aqui tengo q ver bien q devolver para devolver las paginas de error y todo
	PathType	type = getPathType(c.route.diskPath);
	switch (type)
	{
		case PATH_FILE: // solo funciona la funcion en este caso 
			break;
		case PATH_NOT_FOUND:
		case PATH_OTHER:
		case PATH_DIR:
			return (404); //provisional 
		case PATH_FORBIDDEN:
			return (403);
		case PATH_ERROR:

		default:
			return (500);
	}
	std::string response;
	int status = read_file(response, c.route.diskPath.c_str());
	if (status != 0)
		return (status);
	c.response.addToBody(response);

	std::string file_type = getMimeType(c.route.diskPath);
	c.response.setHeader("Content-Type", file_type);
	return (0);
}

void	Server::response_request(Client& c, int code, int i)
{
	int status = prepare_response(c, code);
	if (status != 0)
		c.response.setCode(status);
	else
		c.response.setCode(code);
	c.response.setHeader("Connection", "close");
	c.writebuffer = c.response.toStr();
	c.bitesent = 0;
	c.headersComplete = true;
	fds[i].events = POLLOUT;	
}

int	Server::read_client(int i)
{
	char buf[BUFF_LEN];
	int n = recv(this->fds[i].fd, buf, sizeof(buf), 0);
	if (n <= 0)
	{
		this->close_client(i);
		return (1);
	}

	Client& c = this->clients[this->fds[i].fd];

	bool done = c.parser.feed(buf, n);

	// Momento A: cabeceras listas -> rutear; si ya hay respuesta, no seguimos
	if (handle_headers(c, i))
		return (0);

	// Momento B: el parser terminó (DONE o ERROR)
	if (done && !c.headersComplete)
		handle_request_done(c, i);

	return (0);
}

// Momento A: cabeceras listas y aún sin rutear -> route() una sola vez, SIN esperar al body.
// Devuelve true si ya se ha preparado una respuesta (404/405/301/302/413...).
bool	Server::handle_headers(Client& c, int i)
{
	if (!c.parser.isHeadersProces() || c.parser.statusCode() != 0 || c.routed)
		return (false);

	const HTTPRequest& req = c.parser.getRequest();
	c.route = route(this->listeners[c.listenFd], req);
	c.routed = true;

	if (c.route.status == 0)	// ruta válida: ¿el Content-Length anunciado cabe en la location?
	{
		std::map<std::string, std::string>::const_iterator cl = req.headers.find("content-length");
		if (cl != req.headers.end()
				&& isBodyTooLarge(*c.route.location, std::strtoul(cl->second.c_str(), NULL, 10)))
			c.route.status = 413;
		else
			c.parser.setMaxBody(c.route.location->maxBody);	// para el chunked
	}

	if (c.route.status == 0)
		return (false);

	// 404/405/301/302/413: respondemos YA, sin leer el body
	if (!c.route.redirectUrl.empty())
		c.response.setHeader("Location", c.route.redirectUrl);
	response_request(c, c.route.status, i);
	return (true);
}

// Momento B: el parser terminó (DONE o ERROR) -> montar la respuesta final
void	Server::handle_request_done(Client& c, int i)
{
	int code = (c.parser.statusCode() != 0) ? c.parser.statusCode() : 200;
	// red de seguridad para el chunked: el tamaño real solo se conoce al final
	if (c.parser.statusCode() == 0 && c.route.location
			&& isBodyTooLarge(*c.route.location, c.parser.getRequest().body.size()))
		code = 413;

	response_request(c, code, i);
}

int	Server::write_client(int i)
{
	Client& c = this->clients[fds[i].fd];
	int n = send(this->fds[i].fd, c.writebuffer.c_str() + c.bitesent,
						c.writebuffer.size() - c.bitesent, 0);
	if (n > 0)
		c.bitesent += n;
	if (n <= 0 || c.bitesent == (int)c.writebuffer.size())
	{
		this->close_client(i);
		return (1);
	}
	return (0);
}
