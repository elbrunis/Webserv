#include "Headers.hpp"
#include "Server.hpp"
#include "Client.hpp"
#include "Utils/Utils.hpp"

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