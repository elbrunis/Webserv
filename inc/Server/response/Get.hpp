#ifndef GET_HPP
# define GET_HPP

# include "Client.hpp"
# include "Utils/Utils.hpp"

// Rellena c.response con el fichero, el index o el autoindex de c.route.
// Devuelve 0 si ha ido bien, o el código de error (403, 404, 500...).
int	set_response_body(Client& c, PathType type);

#endif
