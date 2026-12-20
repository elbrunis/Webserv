#ifndef GET_HPP
# define GET_HPP

# include "Client.hpp"
# include "Utils/Utils.hpp"

// GET: rellena c.response con el fichero, el index o el autoindex de c.route.
// Devuelve 0 si ha ido bien, o el código de error (403, 404, 500...).
int	handle_get(Client& c);

#endif
