#include "../../inc/Utils/Utils.hpp"
#include <sys/stat.h>
#include <cerrno>
# include "../../inc/Headers.hpp"

// estoy modificando la original igual haga falta cambiarlo
std::string to_lower(std::string s)   // se pasa por valor (copia)
{
	for (size_t i = 0; i < s.size(); i++)
		s[i] = std::tolower(static_cast<unsigned char>(s[i]));
	return s;
}

std::string	trim(const std::string& s)
{
	size_t first = s.find_first_not_of(" \t");
	if (first == std::string::npos)
		return "";
	size_t last = s.find_last_not_of(" \t");
	return s.substr(first, last - first + 1);
}


// C++98 no tiene std::to_string
std::string	to_string_size(size_t n)
{
	std::ostringstream ss;
	ss << n;
	return ss.str();
}

static std::map<std::string, std::string> initMimeTypes()
{
    std::map<std::string, std::string> m;
    m["html"] = "text/html";
    m["htm"]  = "text/html";
    m["css"]  = "text/css";
    m["js"]   = "application/javascript";
    m["txt"]  = "text/plain";
    m["xml"]  = "text/xml";
    m["json"] = "application/json";
    m["png"]  = "image/png";
    m["jpg"]  = "image/jpeg";
    m["jpeg"] = "image/jpeg";
    m["gif"]  = "image/gif";
    m["svg"]  = "image/svg+xml";
    m["ico"]  = "image/x-icon";
    m["webp"] = "image/webp";
    m["pdf"]  = "application/pdf";
    m["mp4"]  = "video/mp4";
    m["mp3"]  = "audio/mpeg";
    m["zip"]  = "application/zip";
    return m;
}

std::string	getMimeType(const std::string& path)
{
	static std::map<std::string, std::string> mime_types = initMimeTypes();
	size_t dot = path.rfind('.');
	size_t slash = path.rfind('/');

	if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
		return "application/octet-stream";
	std::string ext = to_lower(path.substr(dot + 1)); 

	std::map<std::string, std::string>::const_iterator it = mime_types.find(ext);
	if (it != mime_types.end())
		return (it->second);

	return "application/octet-stream";
}

PathType	getPathType(const std::string& path)
{
	struct stat st;

	if (stat(path.c_str(), &st) < 0)
	{
		// stat falló: errno nos dice por qué (aquí SÍ se puede mirar, la prohibición es solo para read/write/recv/send)
		if (errno == ENOENT || errno == ENOTDIR)
			return PATH_NOT_FOUND;
		if (errno == EACCES)
			return PATH_FORBIDDEN;
		return PATH_ERROR;
	}
	if (S_ISREG(st.st_mode))
		return PATH_FILE;
	if (S_ISDIR(st.st_mode))
		return PATH_DIR;
	return PATH_OTHER;
}

bool	is_dir(const std::string& diskPath, const std::string& name)
{
	std::string path = diskPath + name;
	struct stat st;
	return (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode));
}

int read_file(std::string& response, const char *diskPath)
{
	int fd = open(diskPath, O_RDONLY);
	if (fd < 0)
	{
		if (errno == EACCES)
			return (403);
		return (500);
	}

	char buf[4096];
	ssize_t result;

	while ((result = read(fd, buf, sizeof(buf))) > 0)
	{
		response.append(buf, static_cast<size_t>(result));
	}

	close(fd);

	if (result < 0)
		return (500);

	return (0);
}

std::string	urlEncode(const std::string& s)
{
	const char*	hex = "0123456789ABCDEF";
	std::string	out;

	for (size_t i = 0; i < s.size(); i++)
	{
		unsigned char c = static_cast<unsigned char>(s[i]);	// sin unsigned, la "ñ" sería negativa
		if (std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~' || c == '/')
			out += s[i];
		else
		{
			out += '%';
			out += hex[c / 16];
			out += hex[c % 16];
		}
	}
	return out;
}

std::string	htmlEscape(const std::string& s)
{
	std::string	out;

	for (size_t i = 0; i < s.size(); i++)
	{
		if (s[i] == '<')		out += "&lt;";
		else if (s[i] == '>')	out += "&gt;";
		else if (s[i] == '&')	out += "&amp;";
		else if (s[i] == '"')	out += "&quot;";
		else					out += s[i];
	}
	return out;
}
