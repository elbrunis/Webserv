#include "../inc/Headers.hpp"
#include "../inc/Server.hpp"
#include "../inc/Client.hpp"
#include "../inc/Utils/Utils.hpp"
#include "../inc/Router/Router.hpp"
#include <cstdlib>

Server::Server(const std::vector<ServerConfig>& configs)
{
	std::map<std::string, int> opened;

	for (size_t i = 0; i < configs.size(); i++)
	{
		std::string key = configs[i].host + ":" + to_string_size(configs[i].port);

		if (opened.count(key) == 0)
			opened[key] = setupSocket(configs[i].port);
		listeners[opened[key]].push_back(configs[i]);
	}
}

void	Server::close_client(int i)
{
	this->clients.erase(this->fds[i].fd); // esto es un map y va con entero
	close(this->fds[i].fd);
	this->fds.erase(this->fds.begin() + i); // esto es un vector y va por iterador
}

// true si fd es uno de los sockets de escucha (sus claves en listeners)
bool	Server::isListener(int fd) const
{
	return (this->listeners.count(fd) != 0);
}

int	Server::setupSocket(int port)
{
	int fd_new = -1;

	fd_new = socket(AF_INET, SOCK_STREAM, 0);
	if (fd_new < 0)
		throw std::runtime_error("Error creando el socket");

	// evita "Address already in use" al reiniciar rápido
	int opt = 1;
	setsockopt(fd_new, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	// Preparar la dirección
	struct sockaddr_in address;
	std::memset(&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = INADDR_ANY;
	address.sin_port = htons(port);

	// atar el socket a esa dirección
	if (bind(fd_new, (struct sockaddr*)&address, sizeof(address)) < 0)
	{
		close(fd_new);
		throw std::runtime_error("Error en bind (¿puerto ya en uso?)");
	}

	// ponerlo en modo escucha
	if (listen(fd_new, 128) < 0)
	{
		close(fd_new);
		throw std::runtime_error("Error en listen");
	}

	// no bloqueante: si falla, un accept podría congelar el servidor
	if (fcntl(fd_new, F_SETFL, O_NONBLOCK) < 0)
	{
		close(fd_new);
		throw std::runtime_error("Error en fcntl");
	}

	struct pollfd lisentPfd;
	lisentPfd.fd = fd_new;
	lisentPfd.events = POLLIN;
	lisentPfd.revents = 0;
	this->fds.push_back(lisentPfd);
	return (fd_new);
}

void	Server::accept_new_client(int listenFd)
{
	int new_sockfd = accept(listenFd, NULL, NULL);
	if (new_sockfd < 0)
		return;
	if (fcntl(new_sockfd, F_SETFL, O_NONBLOCK) < 0)
	{
			close(new_sockfd);
			return ;
	}

	struct pollfd	new_fd;
	new_fd.fd = new_sockfd;
	new_fd.events = POLLIN;
	new_fd.revents = 0;
	this->fds.push_back(new_fd);

	this->clients[new_sockfd] = Client();
	this->clients[new_sockfd].listenFd = listenFd;	// por qué socket entró (para el routing)
}
void	Server::response_request(Client& c, int code, int i)
{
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

	// Momento A: cabeceras listas y aún sin rutear -> route() una sola vez, SIN esperar al body
	if (c.parser.isHeadersProces() && c.parser.statusCode() == 0 && !c.routed)
	{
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

		// DEBUG fase 4: qué ha elegido el router
		std::cerr << "[route] server "
				  << (c.route.server->serverNames.empty() ? "(default sin nombre)" : c.route.server->serverNames[0])
				  << " (puerto " << c.route.server->port << ")"
				  << ", location " << (c.route.location ? c.route.location->path : "(ninguna)")
				  << "  <- " << req.method << " " << req.uri
				  << "  => status " << c.route.status << std::endl;

		if (c.route.status != 0)	// 404/405/301/302/413: respondemos YA, sin leer el body
		{
			if (!c.route.redirectUrl.empty())
				c.response.setHeader("Location", c.route.redirectUrl);
			response_request(c, c.route.status, i);
			return (0);
		}
	}

	// Momento B: el parser terminó (DONE o ERROR)
	if (done && !c.headersComplete)
	{
		int code = (c.parser.statusCode() != 0) ? c.parser.statusCode() : 200;
		// red de seguridad para el chunked: el tamaño real solo se conoce al final
		if (c.parser.statusCode() == 0 && c.route.location
				&& isBodyTooLarge(*c.route.location, c.parser.getRequest().body.size()))
			code = 413;
		response_request(c, code, i);
	}

	return (0);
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

void	Server::run()
{
	while(1)
	{
		if (poll(&this->fds[0], this->fds.size(), -1) < 0)
			continue ;	// poll falló: los revents no son fiables, no tocamos nada
		for (size_t i = 0; i < this->fds.size(); i++)
		{
			if (this->isListener(this->fds[i].fd))	// socket de escucha: solo se usa para accept
			{
				if (this->fds[i].revents & POLLIN)
					this->accept_new_client(this->fds[i].fd);
				continue;
			}
			if (this->fds[i].revents & POLLIN) // lee la peticion de un cliente
			{
				if (this->read_client(i))
					i--;
			}
			else if(this->fds[i].revents & POLLOUT)
			{
				if (this->write_client(i))
					i--;
			}
			else if (this->fds[i].revents & (POLLERR | POLLHUP | POLLNVAL))
			{
				this->close_client(i);
				i--;
			}
		}
	}
}