#ifndef CLIENT_HPP
# define CLIENT_HPP

#include <string>
#include "Http/HttpRequest.hpp"
#include "Http/HttpResponse.hpp"
#include "Http/HttpParser.hpp"
#include "Router/Router.hpp"

class	Client
{
	public:
		Client() : listenFd(-1), bitesent(0), headersComplete(false), routed(false) {}

		int				listenFd;	// socket de escucha por el que entró (-1 = sin asignar)
		std::string 	readbuffer;
		std::string 	writebuffer;
		int				bitesent;
		bool			headersComplete;
		RequestParser	parser;
		HTTPResponse	response;
		Route			route;
		bool			routed;		// true cuando ya se ejecutó route() para esta petición
};

#endif