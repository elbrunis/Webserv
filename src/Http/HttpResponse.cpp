#include "../../inc/Http/HttpResponse.hpp"
#include "../../inc/Utils/Utils.hpp"

std::string	HTTPResponse::toStr()
{
	std::ostringstream str;
	str << "HTTP/1.1 " << _code << " " << reason(_code) << "\r\n";

	// siempre se calcula a partir del body real, así nunca se desincroniza
	_headers["Content-Length"] = to_string_size(_body.size());
	for (std::map<std::string, std::string>::const_iterator it = _headers.begin(); it != _headers.end(); ++it)
		str << it->first << ": " << it->second << "\r\n";
	str << "\r\n";
	str << _body;
	return str.str();
}

void		HTTPResponse::setDefaultPage()
{
	std::string	title = to_string_size(_code) + " " + reason(_code);

	_body = "<html>\r\n<head><title>" + title + "</title></head>\r\n"
		"<body>\r\n<center><h1>" + title + "</h1></center>\r\n"
		"<hr><center>webserv</center>\r\n</body>\r\n</html>\r\n";
	_headers["Content-Type"] = "text/html";
}

// en la respuesta el valor lo decidimos nosotros: reemplaza, no concatena
void		HTTPResponse::setHeader(const std::string& n, const std::string& v)
{
	_headers[n] = v;
}
