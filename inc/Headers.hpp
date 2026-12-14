#ifndef HEADERS_HPP
# define HEADERS_HPP

# include <vector>
# include <map>
# include <set>
# include <string>
# include <fstream>
# include <poll.h>
# include <unistd.h>
# include <sys/socket.h>
# include <fcntl.h>
# include <netinet/in.h>
# include <arpa/inet.h>
# include <stdexcept>
# include <iostream>
# include <cstring>
# include <sstream>
# include <algorithm>
# include <cctype>
# include <dirent.h>
# include <sys/stat.h>

// Aquí solo librerías del sistema y constantes: nada de .hpp del proyecto,
// para no crear includes circulares.

// tamaño total del buffer
# define BUFF_LEN 4096

//tamaño maximo de las uri
const size_t MAX_URI_SIZE = 4096;

// body max lenght (tope global de seguridad)
# define MAX_BODY_SIZE 10485760
# define KB 1024

#endif