#ifndef HTTPPARSER_HPP
# define HTTPPARSER_HPP

#include <string>
#include "../Headers.hpp"
#include "HttpRequest.hpp"
#include "HttpResponse.hpp"

class RequestParser
{
	public:
		RequestParser() : _status(0), _state(REQUEST_LINE), _need(0), _headersDone(false), _maxBody(MAX_BODY_SIZE){};
		bool 					feed(const char* data, size_t n);
		int						statusCode();
		const HTTPRequest&      getRequest() const {return _request;}
		bool					isHeadersProces() const;
		void					setMaxBody(size_t n);	// límite de la location (lo pone el Server tras route())
	private:
		enum	State {REQUEST_LINE, HEADERS, BODY, ERROR, CHUNK_SIZE, CHUNK_DATA, CHUNK_TRAILER, CONTENT_LENGTH, DONE};
		bool	nextLine();
		void	parseRequestLine();
		bool	error(int n);
		void	parseHeader();
		void	startBody();
		// utils
		bool	processState();
		bool	processRequestLine();
		bool	processHeaders();
		bool	processContentLength();
		bool	processChunkSize();
		bool	processChunkData();
		bool	processChunkTrailer();

		std::string		_buff;
		std::string		_line;
		HTTPRequest		_request;
		int				_status;
		State			_state;
		size_t			_need;
		bool			_headersDone;
		size_t			_maxBody;	// tope del body; por defecto MAX_BODY_SIZE hasta que el Server lo ajuste
};

#endif