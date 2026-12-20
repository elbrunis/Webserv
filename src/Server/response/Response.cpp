#include "Headers.hpp"
#include "Server.hpp"
#include "Client.hpp"
#include "Router/Router.hpp"
#include "Server/response/Get.hpp"
#include "Server/response/Post.hpp"
#include "Utils/Utils.hpp"


int	Server::prepare_response(Client& c, int code)
{
	if (code != 200 || c.parser.getRequest().method != "GET")
		return (0);
	const std::string& method = c.parser.getRequest().method;

	if (method == "GET")
		return (handle_get(c));
	if (method == "POST")
		return (handle_post(c));
	return (500);
}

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
