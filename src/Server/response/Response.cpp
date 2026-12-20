#include "Headers.hpp"
#include "Server.hpp"
#include "Client.hpp"
#include "Router/Router.hpp"
#include "Server/response/Get.hpp"
#include "Utils/Utils.hpp"


int get(Client& c)
{
	PathType	type = getPathType(c.route.diskPath);
	switch (type)
	{
		case PATH_FILE:
			return (set_response_body(c, PATH_FILE));
		case PATH_DIR:
			return (set_response_body(c, PATH_DIR));
		case PATH_NOT_FOUND:
		case PATH_OTHER:
			return (404);
		case PATH_FORBIDDEN:
			return (403);
		case PATH_ERROR:

		default:
			return (500);
	}
}
int post(Client& c)
{
	(void)c;	// quítalo cuando uses c (evita el error de parámetro sin usar)
	return (0);
}


int	Server::prepare_response(Client& c, int code)
{
	if (code != 200 || c.parser.getRequest().method != "GET")
		return (0);
	const std::string& method = c.parser.getRequest().method;

	if (method == "GET")
		return (get(c));
	if (method == "POST")
		return (post(c));
	return (500);
}


// int	Server::prepare_response(Client& c, int code)
// {
// 	if (code != 200 || c.parser.getRequest().method != "GET")
// 		return (0); // aqui tengo q ver bien q devolver para devolver las paginas de error y todo
// 	PathType	type = getPathType(c.route.diskPath);
// 	switch (type)
// 	{
// 		case PATH_FILE:
// 			return (set_response_body(c, PATH_FILE));
// 		case PATH_DIR:
// 			return (set_response_body(c, PATH_DIR));
// 		case PATH_NOT_FOUND:
// 		case PATH_OTHER:
// 			return (404);
// 		case PATH_FORBIDDEN:
// 			return (403);
// 		case PATH_ERROR:

// 		default:
// 			return (500);
// 	}
// }

void	Server::response_request(Client& c, int code, int i)
{
	int status = prepare_response(c, code);
	int final_code = (status != 0) ? status : code;

	c.response.setCode(final_code);		// antes que la página: se construye a partir del código
	if (final_code >= 300)
	{
		if (!c.route.server)
			c.route.server = &chooseServer(this->listeners[c.listenFd], "");
		c.response.setErrorPage(*c.route.server);
	}	
	c.response.setHeader("Connection", "close");
	c.writebuffer = c.response.toStr();
	c.bitesent = 0;
	c.headersComplete = true;
	fds[i].events = POLLOUT;	
}
