#include "Headers.hpp"
#include "Server.hpp"
#include "Client.hpp"
#include "Router/Router.hpp"
#include "Utils/Utils.hpp"

static int	set_response_file(Client& c, const std::string& diskPath)
{
	std::string response;
	int status = read_file(response, diskPath.c_str());
	if (status != 0)
		return (status);
	c.response.addToBody(response);

	std::string file_type = getMimeType(diskPath);
	c.response.setHeader("Content-Type", file_type); // verificar esto en el caso de ser index ya q diskpath sera carpeta no archivo
	return (0);
}
static bool is_dir(const std::string& diskPath, const std::string& name)
{
	std::string path = diskPath + name;
	struct stat st;
	return (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode));
}

static std::string	write_head(const std::string& path)
{
	return "<html>\n<head><title>Index of " + path + "</title></head>\n"
		"<body>\n<h1>Index of " + path + "</h1><hr><pre><a href=\"../\">../</a>\n";
}

// suffix = "/" para los directorios, "" para los ficheros
static std::string	write_autoindex(const std::vector<std::string>& names, const std::string& suffix)
{
	std::ostringstream index;

	for (std::vector<std::string>::const_iterator it = names.begin(); it != names.end(); ++it)
		index << "<a href=\"" << urlEncode(*it) << suffix << "\">" << htmlEscape(*it) << suffix << "</a>\n";
	return index.str();
}

static int set_autoindex(Client& c)
{
	std::vector<std::string>	file_names;
	std::vector<std::string>	dir_names;

	DIR *dir = opendir(c.route.diskPath.c_str());
	if (dir == NULL)
    	return (errno == EACCES ? 403 : 500);
	struct dirent *entry;
	while ((entry = readdir(dir)) != NULL)
	{
		std::string name(entry->d_name);
		if (name[0] == '.')	// ".", ".." y los ocultos (como NGINX)
			continue;
		if (is_dir(c.route.diskPath, name))
			dir_names.push_back(name);
		else
			file_names.push_back(name);
	}
	std::sort(dir_names.begin(), dir_names.end());
	std::sort(file_names.begin(), file_names.end());
	c.response.setHeader("Content-Type", "text/html");
	c.response.addToBody(write_head(htmlEscape(c.route.path)));
	c.response.addToBody(write_autoindex(dir_names, "/"));
	c.response.addToBody(write_autoindex(file_names, ""));
	c.response.addToBody("</pre><hr></body>\n</html>\n");
	closedir(dir);
	return (0);
}

static int	set_response_body(Client& c, PathType type)
{
	if (type == PATH_FILE)
		return (set_response_file(c, c.route.diskPath));
	if (getPathType(c.route.indexDiskPath) != PATH_NOT_FOUND)
		return (set_response_file(c, c.route.indexDiskPath));
	if (!c.route.location->autoindex)
		return (403);
	return (set_autoindex(c));
}

int	Server::prepare_response(Client& c, int code)
{
	if (code != 200 || c.parser.getRequest().method != "GET")
		return (0); // aqui tengo q ver bien q devolver para devolver las paginas de error y todo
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
	return (0);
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
