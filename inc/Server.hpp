#ifndef SERVER_HPP
# define SERVER_HPP

# include "Headers.hpp"
# include "Client.hpp"
# include "Config/ConfigStructs.hpp"

class	Server
{
	public:
		Server(const std::vector<ServerConfig>& configs);
		void	run();
	private:
		std::map<int, std::vector<ServerConfig> >	listeners;	// fd de escucha -> sus server blocks
		std::vector<struct pollfd>					fds;
		std::map<int, Client>						clients;
		void	accept_new_client(int listenFd);
		int		read_client(int i);
		int		write_client(int i);
		void	close_client(int i);
		int		setupSocket(int port);
		bool	isListener(int fd) const;
		void	response_request(Client& c, int code, int i);
		bool	handle_headers(Client& c, int i);
		void	handle_request_done(Client& c, int i);
		int		prepare_response(Client& c, int code);

};

#endif