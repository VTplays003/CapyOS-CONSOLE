#pragma once
//boost and openssl includes
#include <boost/version.hpp>
#include <boost/beast.hpp>
#include <boost/beast/http.hpp>
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <boost/json.hpp>
#include <openssl/ssl.h>
#include <openssl/evp.h>
//regular includes
#include <iostream>
#include <string>
#include <cstdlib>
#include <chrono>
#include <vector>
#include <stdexcept>
#include <list>
#include <algorithm>
#include <Windows.h>
#include <wincred.h>

namespace beast = boost::beast;   
namespace http = beast::http;     
namespace net = boost::asio;        
namespace ssl = net::ssl;
namespace json = boost::json;
using tcp = net::ip::tcp;


class InteractionSystem
{
public:
	struct HttpTarget
	{
		std::string host;
		std::vector<std::string> AvailableTargets;
		int authType = 0;
		//the msvc might be vibe coded because for some damn reason it keeps
		//giving me a warning for "authType is not init" BUT IT LITERALLY IS ON
		//THE DAMN LINE ABOVE. IT'S ALSO ON THE WRONG LINE.
		std::optional<std::string> authToken = std::nullopt;
	};
	void SetupConnectionWTools()
	{
		std::cout << "Welcome to CapyManager, an app used to communicate with the internet through api calls and stuff." << "\n";
		std::cout << "Disclaimer: Please don't use this for ACTUAL work like a job. As it might be insecure, and this is a more of a way learning how to make API calls." << "\n";
		std::cout << "This tool is still in development, so please be patient with it." << "\n";
		std::cout << "Here, you will be setting up availible connections for NetworkSystem to use." << "\n"; 
		//i would add saving here but im lazy, ill program it later.
		while (true)
		{
			HttpTarget connection;
			std::cout << "Enter host name (e.g. github.com) or 'exit' if you want to finish: " << "\n";
			std::getline(std::cin, connection.host);
			if (connection.host == "exit")
			{
				break;
			}
			else
			{
				std::cout << "Enter availible targets (e.g. /api/v1/users) for " << connection.host << " and leave empty to end: " << "\n";
				while (true)
				{
					std::string target;
					std::getline(std::cin, target);
					if (target.empty())
					{
						break;
					}
					connection.AvailableTargets.push_back(target);
				}
			}
			connections.insert(std::make_pair(connection.host, connection));
		}
	}
	std::pair<std::string, std::string> GetUserConnectionInput()
	{
		std::string host, target;
		std::cout << "Availible hosts: ";
		for (const auto& pair : connections)
		{
			std::cout << pair.first << "\n";
		}
		std::cout << "Enter host: ";
		std::getline(std::cin, host);
		if (connections.find(host) == connections.end())
		{
			std::cout << "Host not found. Please check your input." << "\n";
			return std::make_pair("", "");
		}
		std::cout << "Availible targets for " << host << ": ";
		for (const auto& available_target : connections.at(host).AvailableTargets)
		{
			std::cout << available_target << "\n";
		}
		std::cout << "Enter target for " << host << ": ";
		std::getline(std::cin, target);
		std::cout << "You have selected host: " << host << " and target: " << target << "\n";
		if (host.empty() || target.empty())
		{
			std::cout << "Host or target is empty. Please check your input." << "\n";
			return std::make_pair("", "");
		}
		//why the hell does this have to be so long?
		else if (std::find(connections.at(host).AvailableTargets.begin(), connections.at(host).AvailableTargets.end(), target) == connections.at(host).AvailableTargets.end())
		{
			std::cout << "Target not found for the selected host. Please check your input." << "\n";
			return std::make_pair("", "");
		}
		return std::make_pair(host, target);
	}
	void DisplayConnections()
	{
		std::cout << "Availible connections:" << "\n";
		for (const auto& pair : connections)
		{
			std::cout << "Host: " << pair.first << "\n";
			std::cout << "Targets: " << "\n";
			for (const auto& target : pair.second.AvailableTargets)
			{
				std::cout << target << "\n";
			}
			std::cout << "\n";
		}
	}
	std::unordered_map<std::string, HttpTarget>& AccessConnections()
	{
		return connections;
	}
private:
	//there could be a better way of storing this, but for now this is how we will do it.
	std::unordered_map<std::string, HttpTarget> connections;
};

class NetworkSystem
{
public:
	static void ConnectToTool(const std::pair<std::string, std::string>& connection)
	{
		if (connection == std::make_pair("", ""))
		{
			std::cout << "Invalid connection. Please check your input." << "\n";
			return;
		}
		try 
		{
			const std::string& host = connection.first;
			const std::string& target = connection.second;
			const std::string port = "443"; // Default HTTPS port
			net::io_context ioc;
			ssl::context ctx(ssl::context::tls_client);

			ctx.set_options(
				ssl::context::default_workarounds |
				ssl::context::no_sslv2 |
				ssl::context::single_dh_use);

			beast::error_code ec;
			ctx.set_default_verify_paths(ec);
			ctx.load_verify_file("cacert.pem", ec);
			if (ec)
			{
				std::cerr << "Warning: Could not load default verify paths: " << ec.message() << std::endl;
				return;
			}
			ctx.set_verify_mode(ssl::verify_peer);

			tcp::resolver resolver(ioc);
			ssl::stream<beast::tcp_stream> stream(ioc, ctx);
			//verify hostname
			stream.set_verify_callback(ssl::host_name_verification(host));

			if (!SSL_set_tlsext_host_name(stream.native_handle(), host.c_str()))
			{
				beast::error_code ec{ static_cast<int>(::ERR_get_error()), net::error::get_ssl_category() };
				throw beast::system_error{ ec };
			}

			beast::flat_buffer buffer;
			http::response<http::string_body> res;
			auto endpoints = resolver.resolve(host, port);
			net::connect(stream.lowest_layer(), endpoints);

			stream.handshake(ssl::stream_base::client);

			http::request<http::string_body> req{ http::verb::get, target, 11 };
			req.set(http::field::host, host);
			req.set(http::field::user_agent, "CapyOS/0.2");
			req.set(http::field::accept, "application/json");
			http::write(stream, req);
			http::read(stream, buffer, res);
			std::cout << "Response: " << res << std::endl;
			json::value data = json::parse(res.body());

			beast::error_code close_ec;
			stream.shutdown(close_ec);
		}
		catch (const std::exception& e)
		{
			std::cerr << "Error: " << e.what() << std::endl;
		}
		

	}
	static bool TestConnection()
	{
		try
		{
			//network variables
			const std::string host = "httpbin.org";
			const std::string port = "443";
			const std::string target = "/get";

			net::io_context ioc;
			ssl::context ctx(ssl::context::tls_client);

			ctx.set_options(
				ssl::context::default_workarounds |
				ssl::context::no_sslv2 |
				ssl::context::single_dh_use);

			beast::error_code ec;
			ctx.set_default_verify_paths(ec);
			if (ec)
			{
				std::cerr << "Warning: Could not load default verify paths: " << ec.message() << std::endl;
			}

			ctx.load_verify_file("cacert.pem", ec);
			ctx.set_verify_mode(ssl::verify_peer);  

			tcp::resolver resolver(ioc);
			ssl::stream<beast::tcp_stream> stream(ioc, ctx);
			if (!SSL_set_tlsext_host_name(stream.native_handle(), host.c_str()))
			{
				beast::error_code ec{static_cast<int>(::ERR_get_error()), net::error::get_ssl_category()};
				throw beast::system_error{ec};
			}

			beast::flat_buffer buffer;
			http::response<http::string_body> res;

			auto endpoints = resolver.resolve(host, port);
			net::connect(stream.lowest_layer(), endpoints);

			stream.handshake(ssl::stream_base::client);

			http::request<http::string_body> req{ http::verb::get, target, 11 };
			req.set(http::field::host, host);
			req.set(http::field::user_agent, "CapyOS/0.2");
			req.set(http::field::accept, "application/json");
			http::write(stream, req);
			http::read(stream, buffer, res);
			std::cout << "Response: " << res << std::endl;
			json::value data = json::parse(res.body());
			std::cout << "Network connection test successful!" << std::endl;

			beast::error_code close_ec;
			stream.shutdown(close_ec);

			return true;

		}
		catch (const std::exception& e)
		{
			std::cerr << "Error: " << e.what() << std::endl;
			return false;
		}

	}
	static bool exitTerminal()
	{
		std::string userInput;
		std::cout << "Are you sure you want to exit the Network Terminal? (y/n): " << "\n";
		std::getline(std::cin, userInput);
		if (userInput == "y" || userInput == "Y")
		{
			std::cout << "Exiting Network Terminal..." << "\n";
			return true;
		}
		else if (userInput == "n" || userInput == "N")
		{
			std::cout << "Continuing in Network Terminal..." << "\n";
			return false;
		}
		else
		{
			std::cout << "Invalid input. Please enter 'y' or 'n'." << "\n";
			return exitTerminal(); 
		}
	}

private:
};
//now this is complex hold on
class AuthorizationSystem 
{
public:
	//when I tried to make connections from interactionSystem static it gave me the wall of text. i dont know why other than the fact it could
	//be because you literally can't make an unordered_map static, but then, why not say that instead of giving me the wall of text taller than 
	//the great wall of china
	static void SetupAuthTools(InteractionSystem& interactionSys)
	{
		/*
		struct HttpTarget
	{
		std::string host;
		std::vector<std::string> AvailableTargets;
		int authType = 0;
		std::optional<std::string> authToken = std::nullopt;
	};
		*/
		std::list<std::string> AuthTypes = { "None", "Basic", "Bearer", "ApiKey", "OAuth2", "Cookie", "Digest", "HMAC", "MutualTLS" };
		auto& connections = interactionSys.AccessConnections();
		std::cout << "Availible links: " << "\n";
		for (const auto& connect : connections)
		{
			std::cout << connect.first << "\n";
			std::cout << "Availible Endpoints for: " << connect.first << "\n";
			for (const auto& targets : connect.second.AvailableTargets)
			{
				std::cout << targets << "\n";
			}
		}
		std::cout << "Enter the host you want to set up authorization for (you will have to do research on the api authorization guides): " << "\n";
		std::string hostInput;
		std::string authInput;
		std::getline(std::cin, hostInput);
		auto it = connections.find(hostInput);
		if (hostInput == it->first)
		{
			for (std::string auth : AuthTypes)
			{
				std::cout << auth << "\n";
			}
			std::cout << "Enter the authorization type for " << hostInput << ": " << "\n"; 
			std::getline(std::cin, authInput);
			auto findAuthType = std::find(AuthTypes.begin(), AuthTypes.end(), authInput);
			if (findAuthType != AuthTypes.end())
			{
				std::cout << "You have selected: " << *findAuthType << "\n";
				it->second.authType = AuthorizationSystem::Parse2AuthType(authInput, 0);
			}
			else
			{
				std::cout << "Invalid authorization type." << "\n";
			}
			std::cout << "It is now time to enter the authorization token for " << hostInput << "\n";
			AuthorizationSystem::SetupCred(hostInput, it->second.authToken);
		}
	}
	//yummy windows credential manager.
	bool TestCredential()
	{
		CREDENTIALW credential = {};
		credential.Persist = CRED_PERSIST_LOCAL_MACHINE; //tells us "keep on computer"
		credential.Type = CRED_TYPE_GENERIC;
		wchar_t targetName[] = L"CapyOS/CapyManager/CredTest";
		credential.TargetName = targetName;
		//avoiding the "i change this now good luck" reinterpret cast
		std::vector<BYTE> testSecret = { 'l', 'o', 'l' };
		credential.CredentialBlob = testSecret.data();
		credential.CredentialBlobSize = static_cast<DWORD>(testSecret.size());
		//doing this because im TESTING it
		credential.UserName = nullptr;
		bool storeSuccess = CredWriteW(&credential, 0);
		if (storeSuccess)
		{
			std::cout << "Credential Write Test: Success" << "\n";
		}
		else
		{
			std::cout << "Credential Write Test: Failure" << "\n";
			std::cout << "Caused by: " << GetLastError() << "\n";
			return false;
		}
		PCREDENTIAL readCred = nullptr;
		bool ReadSuccess = CredReadW(targetName, CRED_TYPE_GENERIC, 0, &readCred);
		if (ReadSuccess && (std::equal(testSecret.begin(), testSecret.end(), readCred->CredentialBlob) && readCred->CredentialBlobSize == static_cast<DWORD>(testSecret.size())))
		{
			std::cout << readCred->CredentialBlob << "\n";
			std::cout << readCred->CredentialBlobSize << "\n";
			std::cout << "Credential Read Test: Success" << "\n";
		}
		else
		{
			std::cout << "Credential Read Test: Failure" << "\n";
			CredFree(readCred);
			return false;
		}
		CredFree(readCred);
		return true;
	}
private:
	enum class AuthType
	{
		None,
		Basic,
		Bearer,
		ApiKey,
		OAuth2,
		Cookie,
		Digest,
		HMAC,
		MutualTLS
	};
	static int Parse2AuthType(const std::string& input, int mode)
	{
		//WHERE ARE MY CURLY BRACES 
		//idk who actually just auto completes my code for me but this looks weird.
		if (mode == 0)
		{
			if (input == "None")
				return static_cast<int>(AuthType::None);
			else if (input == "Basic")
				return static_cast<int>(AuthType::Basic);
			else if (input == "Bearer")
				return static_cast<int>(AuthType::Bearer);
			else if (input == "ApiKey")
				return static_cast<int>(AuthType::ApiKey);
			else if (input == "OAuth2")
				return static_cast<int>(AuthType::OAuth2);
			else if (input == "Cookie")
				return static_cast<int>(AuthType::Cookie);
			else if (input == "Digest")
				return static_cast<int>(AuthType::Digest);
			else if (input == "HMAC")
				return static_cast<int>(AuthType::HMAC);
			else if (input == "MutualTLS")
				return static_cast<int>(AuthType::MutualTLS);
		}
		throw std::invalid_argument("Invalid authorization type");
	}
	//different from auth tools because this is for the actual setup. SetupAuthTools is for selecting the auth type for a specific connection. This is for setting up the actual credentials.
	static void SetupCred(std::string host, std::optional<std::string> authToken)
	{
		
	}
};