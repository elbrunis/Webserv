#ifndef HTTP_RESPONSE_HPP
# define HTTP_RESPONSE_HPP


#include "../Headers.hpp"
#include "../Config/ConfigStructs.hpp"

class HTTPResponse
{
	public:
		HTTPResponse() : _code(200){};
		void		setHeader(const std::string& n, const std::string& v);
		void		addToBody(const std::string& body){_body += body;}
		void		setCode(int code){_code = code;}
		std::string	toStr();
		void		setErrorPage(const ServerConfig& server);
	private:
		int									_code;
		std::map<std::string, std::string>	_headers;
		std::string 						_body;
		void				setDefaultPage();
		static const char*	reason(int c)
		{
			switch (c)
			{
				case 200: return "OK";						case 201: return "Created";
				case 204: return "No Content";				case 301: return "Moved Permanently";
				case 302: return "Found";					case 400: return "Bad Request";
				case 403: return "Forbidden";				case 404: return "Not Found";
				case 405: return "Method Not Allowed";		case 408: return "Request Timeout";
				case 413: return "Payload Too Large";		case 414: return "URI Too Long";
				case 431: return "Request Header Fields Too Large";
				case 500: return "Internal Server Error";	case 501: return "Not Implemented";
				case 504: return "Gateway Timeout";			case 505: return "HTTP Version Not Supported";
				default: return "Unknown";
			}
		}
};

#endif
