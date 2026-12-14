#include "../../inc/Http/HttpResponse.hpp"
#include "../../inc/Utils/Utils.hpp"
#include "../../inc/Router/Router.hpp"

std::string	HTTPResponse::toStr()
{
	std::ostringstream str;
	str << "HTTP/1.1 " << _code << " " << reason(_code) << "\r\n";

	// siempre se calcula a partir del body real, así nunca se desincroniza
	_headers["Content-Length"] = to_string_size(_body.size());
	_headers["Server"] = "webserv";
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
void		HTTPResponse::setErrorPage(const ServerConfig& server)
{
	std::map<int, std::string>::const_iterator it = server.errorPages.find(_code);
	if (it == server.errorPages.end())
		{setDefaultPage(); return;}
	// como NGINX: la URI de la página se resuelve con el root de SU location
	std::string root = server.root;
	const LocationConfig* loc = chooseLocation(server.locations, it->second);
	if (loc)
		root = loc->root;
	std::string diskPath = buildDiskPath(root, it->second);
	if (getPathType(diskPath) != PATH_FILE)
		{setDefaultPage(); return;}
	std::string response;
	if (read_file(response, diskPath.c_str()) != 0)
		{setDefaultPage(); return;}
	_body = response;
	_headers["Content-Type"] = getMimeType(diskPath);
}