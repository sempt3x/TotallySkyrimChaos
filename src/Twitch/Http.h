#pragma once

namespace Chaos::Http
{
	struct Response
	{
		int           status{ 0 };  // HTTP status, 0 = no response (network error)
		std::string   body;
		std::uint32_t error{ 0 };   // WinHTTP error code when status == 0

		[[nodiscard]] bool Ok() const { return status >= 200 && status < 300; }
	};

	// Blocking HTTPS request (port 443). Use from background threads only.
	Response Request(std::wstring_view a_method, std::wstring_view a_host, std::wstring_view a_path,
		std::wstring_view a_headers = {}, std::string_view a_body = {});

	// application/x-www-form-urlencoded body
	std::string Form(std::initializer_list<std::pair<std::string_view, std::string_view>> a_fields);

	std::string  ErrorText(std::uint32_t a_error);
	std::wstring Widen(std::string_view a_utf8);
}
