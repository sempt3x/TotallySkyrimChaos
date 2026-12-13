#include "Twitch/Http.h"

#include <Windows.h>
#include <winhttp.h>

namespace Chaos::Http
{
	namespace
	{
		struct Handle
		{
			HINTERNET h{ nullptr };
			~Handle()
			{
				if (h) {
					WinHttpCloseHandle(h);
				}
			}
		};
	}

	std::wstring Widen(std::string_view a_utf8)
	{
		if (a_utf8.empty()) {
			return {};
		}
		const int    length = MultiByteToWideChar(CP_UTF8, 0, a_utf8.data(), static_cast<int>(a_utf8.size()), nullptr, 0);
		std::wstring result(static_cast<std::size_t>(std::max(0, length)), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, a_utf8.data(), static_cast<int>(a_utf8.size()), result.data(), length);
		return result;
	}

	std::string ErrorText(std::uint32_t a_error)
	{
		switch (a_error) {
		case ERROR_WINHTTP_NAME_NOT_RESOLVED:
			return "server name not resolved (no internet?)";
		case ERROR_WINHTTP_CANNOT_CONNECT:
			return "cannot connect";
		case ERROR_WINHTTP_TIMEOUT:
			return "timeout";
		case ERROR_WINHTTP_CONNECTION_ERROR:
			return "connection reset";
		case ERROR_WINHTTP_SECURE_FAILURE:
			return "TLS error";
		case ERROR_WINHTTP_OPERATION_CANCELLED:
			return "closed";
		default:
			return std::format("WinHTTP error {}", a_error);
		}
	}

	std::string Form(std::initializer_list<std::pair<std::string_view, std::string_view>> a_fields)
	{
		const auto encode = [](std::string_view a_text) {
			std::string out;
			for (const unsigned char c : a_text) {
				if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
					out.push_back(static_cast<char>(c));
				} else if (c == ' ') {
					out.push_back('+');
				} else {
					out += std::format("%{:02X}", c);
				}
			}
			return out;
		};

		std::string body;
		for (const auto& [key, value] : a_fields) {
			if (!body.empty()) {
				body.push_back('&');
			}
			body += encode(key);
			body.push_back('=');
			body += encode(value);
		}
		return body;
	}

	Response Request(std::wstring_view a_method, std::wstring_view a_host, std::wstring_view a_path,
		std::wstring_view a_headers, std::string_view a_body)
	{
		Response response;
		const auto fail = [&]() {
			response.error = GetLastError();
			return response;
		};

		Handle session{ WinHttpOpen(L"TotallySkyrimChaos", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0) };
		if (!session.h) {
			session.h = WinHttpOpen(L"TotallySkyrimChaos", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
		}
		if (!session.h) {
			return fail();
		}
		WinHttpSetTimeouts(session.h, 10'000, 10'000, 15'000, 15'000);

		const std::wstring host(a_host);
		Handle             connection{ WinHttpConnect(session.h, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0) };
		if (!connection.h) {
			return fail();
		}

		const std::wstring method(a_method);
		const std::wstring path(a_path);
		Handle             request{ WinHttpOpenRequest(connection.h, method.c_str(), path.c_str(), nullptr, WINHTTP_NO_REFERER,
					WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) };
		if (!request.h) {
			return fail();
		}

		const std::wstring headers(a_headers);
		const BOOL         sent = WinHttpSendRequest(request.h,
					headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(), headers.empty() ? 0 : static_cast<DWORD>(-1L),
					a_body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(a_body.data()), static_cast<DWORD>(a_body.size()),
					static_cast<DWORD>(a_body.size()), 0);
		if (!sent || !WinHttpReceiveResponse(request.h, nullptr)) {
			return fail();
		}

		DWORD status = 0;
		DWORD size = sizeof(status);
		WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);

		std::array<char, 4096> buffer{};
		for (;;) {
			DWORD read = 0;
			if (!WinHttpReadData(request.h, buffer.data(), static_cast<DWORD>(buffer.size()), &read)) {
				return fail();
			}
			if (read == 0) {
				break;
			}
			response.body.append(buffer.data(), read);
			if (response.body.size() > (1 << 20)) {
				break;
			}
		}
		response.status = static_cast<int>(status);
		return response;
	}
}
