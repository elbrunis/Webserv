#include "Headers.hpp"
#include "Server.hpp"
#include "Client.hpp"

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
