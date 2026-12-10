/*
 * src/Console/MCP/Protocol.hpp
 * This file is part of Emeraude-Engine
 *
 * Copyright (C) 2010-2026 - Sébastien Léon Claude Christian Bémelmans "LondNoir" <londnoir@gmail.com>
 *
 * Emeraude-Engine is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * Emeraude-Engine is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with Emeraude-Engine; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * Complete project and additional information can be found at :
 * https://github.com/EmeraudeEngine/emeraude-engine
 *
 * --- THIS IS AUTOMATICALLY GENERATED, DO NOT CHANGE ---
 */

#pragma once

/* STL inclusions. */
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for usages. */
#include "Console/Argument.hpp"
#include "Console/Output.hpp"

namespace EmEn
{
	class Identification;
}

namespace EmEn::Console
{
	class Command;
	class CommandSignature;
	class Controller;
}

namespace EmEn::Console::MCP
{
	class Configuration;
}

/*
 * The Model Context Protocol semantics of the engine's MCP server — everything that is not a socket:
 * tool names, tool definitions projected from the typed console commands, JSON arguments → console
 * arguments, console outputs → a tool result, JSON-RPC envelopes. The transport is Server.hpp.
 *
 * Specification: https://modelcontextprotocol.io/specification/2026-07-28 (current, stateless) and the
 * handshake era it stays compatible with (2025-11-25, 2025-06-18, 2025-03-26: `initialize`). The server
 * is DUAL-ERA (owner decision 2026-09-27): Claude Code's v1 client runtime only speaks the handshake era.
 */
namespace EmEn::Console::MCP
{
	/** @brief The current, stateless revision. */
	static constexpr auto ModernVersion{"2026-07-28"};

	/** @brief The handshake-era revisions also served, newest first (the first is answered to an unknown one). */
	static constexpr std::array< const char *, 3 > LegacyVersions{"2025-11-25", "2025-06-18", "2025-03-26"};

	/**
	 * @brief The engine's name in the announcement. `serverInfo.name` is the APPLICATION's (owner decision,
	 * 2026-11-28); the engine is cited in `serverInfo.title` and in the first sentence of the instructions.
	 */
	static constexpr auto EngineName{"emeraude-engine"};

	/**
	 * @brief The number of characters of instructions a client is known to keep: Claude Code cuts a server's
	 * instructions at 4096 characters, silently for the model (MEASURED 2026-11-29 with Claude Code 2.1.332 — its
	 * debug log says "Server instructions truncated from 4174 to 4096 chars"; the specification sets no limit).
	 * Beyond it the server still announces the whole text and traces a warning at start-up.
	 */
	static constexpr size_t ClientInstructionsBudget{4096};

	/* NOTE: the longest tool name is not a constant any more: it follows the client name the application declares
	 * (Configuration::maxToolNameLength(), owner decision 2026-12-10). */

	/** @brief The long edge of the reduced image a capture tool returns, in pixels. */
	static constexpr uint32_t ReducedImageMaxEdge{1568};

	/* JSON-RPC and MCP error codes. */
	static constexpr int ParseErrorCode{-32700};
	static constexpr int InvalidRequestCode{-32600};
	static constexpr int MethodNotFoundCode{-32601};
	static constexpr int InvalidParamsCode{-32602};
	static constexpr int InternalErrorCode{-32603};
	static constexpr int HeaderMismatchCode{-32020};
	static constexpr int UnsupportedProtocolVersionCode{-32022};

	/* The `_meta` keys of the modern revision. */
	static constexpr auto MetaProtocolVersionKey{"io.modelcontextprotocol/protocolVersion"};
	static constexpr auto MetaServerInfoKey{"io.modelcontextprotocol/serverInfo"};
	static constexpr auto MetaSubscriptionIdKey{"io.modelcontextprotocol/subscriptionId"};

	/**
	 * @brief The `_meta` key of a `tools/list` result that lists the typed commands NOT exposed as tools because
	 * their name is invalid or collides (one sentence each; an empty array when every command is a tool).
	 * @note A rejected command used to be told by a start-up warning only: two commands stayed out of reach of
	 * every MCP client for weeks. The conformance bench fails on a non-empty list.
	 */
	static constexpr auto MetaRejectedCommandsKey{"org.emeraude-engine/rejectedCommands"};

	/** @brief The `_meta` key of a `tools/list` result that gives the client name the tool names are budgeted for. */
	static constexpr auto MetaClientNameKey{"org.emeraude-engine/clientName"};

	/** @brief The `_meta` key of a `tools/list` result that gives the longest tool name accepted for that client name. */
	static constexpr auto MetaMaxToolNameLengthKey{"org.emeraude-engine/maxToolNameLength"};

	/**
	 * @brief One exposed tool: a typed console command under its MCP name.
	 * @note The command pointer is only valid during the main-thread pass that built the list.
	 */
	class Tool final
	{
		public:

			/**
			 * @brief Constructs a tool.
			 * @param name The MCP tool name [std::move].
			 * @param path The console path of the command [std::move].
			 * @param command The command (not owned, main-thread pass only).
			 */
			Tool (std::string name, std::string path, const Command * command) noexcept
				: m_name{std::move(name)},
				m_path{std::move(path)},
				m_command{command}
			{

			}

			/**
			 * @brief Returns the MCP tool name.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			name () const noexcept
			{
				return m_name;
			}

			/**
			 * @brief Returns the console path of the command.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			path () const noexcept
			{
				return m_path;
			}

			/**
			 * @brief Returns the command.
			 * @return const Command *
			 */
			[[nodiscard]]
			const Command *
			command () const noexcept
			{
				return m_command;
			}

		private:

			std::string m_name;
			std::string m_path;
			const Command * m_command;
	};

	/**
	 * @brief Returns the MCP tool name of a console path: the object that holds the command, its `Service` suffix
	 * dropped, then the command (`Core.SceneManagerService.PostProcess.select` → `PostProcess_select`,
	 * `Core.RendererService.screenshot` → `Renderer_screenshot`, `Stage.loadDemo` → `Stage_loadDemo`). A command
	 * of `Core` itself is named alone (`Core.shutdown` → `shutdown`).
	 * @note The object-command rule (owner decision, 2026-12-10) replaced the full path, whose longest names no
	 * longer fit once a client registers the server under a name longer than 8 characters. Two commands that end
	 * up with the same name collide: collectTools() refuses both and says so.
	 * @param consolePath The dotted console path.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string toolName (const std::string & consolePath) noexcept;

	/**
	 * @brief Returns whether a tool name is exposable: 1 to maxLength characters of `A-Za-z0-9_-`.
	 * @param name The tool name.
	 * @param maxLength The longest name accepted (Configuration::maxToolNameLength()).
	 * @return bool
	 */
	[[nodiscard]]
	bool isValidToolName (const std::string & name, size_t maxLength) noexcept;

	/** @brief What collectTools() found in the console tree. */
	struct ToolCollection
	{
		/** @brief The exposed tools. */
		std::vector< Tool > tools;
		/** @brief One sentence per exposed command left out (invalid name, collision). */
		std::vector< std::string > rejections;
		/** @brief Each path of the exposure list that covers no command of the current tree. */
		std::vector< std::string > unmatchedPaths;
	};

	/**
	 * @brief Walks the console tree and returns every exposed command as a tool, one per command (aliases merged).
	 * @note Main thread only. A command the exposure list hides is simply absent (it stays a console command); a
	 * name that is invalid or collides is left out and described in the rejections.
	 * @param controller The console controller.
	 * @param configuration The application's configuration (the exposure list).
	 * @param maxToolNameLength The longest tool name accepted for the client name in use.
	 * @return ToolCollection
	 */
	[[nodiscard]]
	ToolCollection collectTools (const Controller & controller, const Configuration & configuration, size_t maxToolNameLength) noexcept;

	/**
	 * @brief Returns the MCP definition of a tool (name, title, description, inputSchema, annotations).
	 * @param tool The tool.
	 * @return Json::Value
	 */
	[[nodiscard]]
	Json::Value toolDefinition (const Tool & tool) noexcept;

	/**
	 * @brief Converts the named JSON arguments of a tool call to the positional console arguments.
	 * @note An omitted optional argument before a supplied one becomes an Undefined hole, which the typed
	 * binding reads as "not supplied". Type and range checks are left to the binding, which names the
	 * parameter; this only rejects what cannot become an argument at all.
	 * @param signature The command signature.
	 * @param arguments The `arguments` object of the call (null or absent = none).
	 * @param output Receives the positional arguments.
	 * @param error Receives the reason of a refusal.
	 * @return bool
	 */
	[[nodiscard]]
	bool jsonToArguments (const CommandSignature & signature, const Json::Value & arguments, Arguments & output, std::string & error) noexcept;

	/**
	 * @brief Builds the result of a tool call from the command's outputs (reads and reduces image files).
	 * @param succeeded Whether the command succeeded (`isError` is its negation).
	 * @param outputs The command outputs.
	 * @param modern Whether the call used the modern revision.
	 * @return Json::Value
	 */
	[[nodiscard]]
	Json::Value callResult (bool succeeded, const Outputs & outputs, bool modern) noexcept;

	/**
	 * @brief Reads an image file and encodes it as a PNG whose long edge is at most maxEdge (area filter).
	 * @param filePath The image file.
	 * @param maxEdge The longest edge allowed, in pixels.
	 * @param png Receives the PNG bytes.
	 * @param error Receives the reason of a failure.
	 * @return bool
	 */
	[[nodiscard]]
	bool reducedPNG (const std::filesystem::path & filePath, uint32_t maxEdge, std::vector< std::byte > & png, std::string & error) noexcept;

	/**
	 * @brief Returns the protocol versions this server supports, modern first.
	 * @return Json::Value
	 */
	[[nodiscard]]
	Json::Value supportedVersions () noexcept;

	/**
	 * @brief Returns whether a version is one of the handshake-era versions served.
	 * @param version The version.
	 * @return bool
	 */
	[[nodiscard]]
	bool isLegacyVersion (const std::string & version) noexcept;

	/**
	 * @brief Returns the engine's own instructions, the part every application shares.
	 * @return const char *
	 */
	[[nodiscard]]
	const char * engineInstructions () noexcept;

	/**
	 * @brief Returns the `serverInfo` object: `name` and `version` are the application's, `title` cites the engine
	 * and its version ("<application> (emeraude-engine <version>)").
	 * @note Every string is made valid UTF-8 (an invalid sequence becomes U+FFFD): the answer is JSON.
	 * @param identification The application identification.
	 * @return Json::Value
	 */
	[[nodiscard]]
	Json::Value makeServerInfo (const Identification & identification) noexcept;

	/**
	 * @brief Returns the instructions announced to the model (discover, initialize): one sentence naming the
	 * application and the engine, the engine's instructions, then the application's supplement when there is one.
	 * @note Pure composition: the caller has already refused a supplement that is too long. The result is valid
	 * UTF-8 (an invalid sequence becomes U+FFFD).
	 * @param identification The application identification.
	 * @param supplement The application's instructions supplement; empty = none.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string composeInstructions (const Identification & identification, std::string_view supplement) noexcept;

	/**
	 * @brief Returns the number of characters (code points) of a valid UTF-8 text.
	 * @param utf8 The text.
	 * @return size_t
	 */
	[[nodiscard]]
	size_t characterCount (std::string_view utf8) noexcept;

	/**
	 * @brief What the server announces about itself: its identity and its instructions.
	 * @note Built once, before the network thread starts, and never changed: read by every thread without a lock.
	 */
	struct Announcement final
	{
		/** @brief The `serverInfo` object (makeServerInfo()). */
		Json::Value serverInfo{Json::objectValue};
		/** @brief The instructions (composeInstructions()). */
		std::string instructions;
	};

	/**
	 * @brief Returns a JSON-RPC success envelope. A modern result gets `resultType` and the server identity.
	 * @param announcement What the server announces: its `serverInfo` is copied into a modern result.
	 * @param id The request id.
	 * @param modern Whether the request used the modern revision.
	 * @param result The result object [std::move].
	 * @return Json::Value
	 */
	[[nodiscard]]
	Json::Value makeResult (const Announcement & announcement, const Json::Value & id, bool modern, Json::Value result) noexcept;

	/**
	 * @brief Returns a JSON-RPC error envelope.
	 * @param id The request id (null when unknown).
	 * @param code The error code.
	 * @param message The error message.
	 * @param data Optional error data.
	 * @return Json::Value
	 */
	[[nodiscard]]
	Json::Value makeError (const Json::Value & id, int code, const std::string & message, const Json::Value & data = Json::Value{Json::nullValue}) noexcept;

	/**
	 * @brief Serializes a JSON value compactly, on one line, with full floating point precision.
	 * @note Not FastJSON::stringify(), which writes 5 significant digits: a node position read back
	 * through a tool must not lose its decimals.
	 * @param value The value.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string serialize (const Json::Value & value) noexcept;

	/**
	 * @brief Returns an object's member, or a null value when the holder is not an object or lacks it.
	 * @note ⚠️ The ONLY way to read client JSON here. jsoncpp is built without exceptions: reading a member
	 * of an array, or `asString()` on an object, calls abort() — one malformed request would kill the engine.
	 * @param holder The value that should be an object.
	 * @param key The member name.
	 * @return const Json::Value &
	 */
	[[nodiscard]]
	const Json::Value & member (const Json::Value & holder, const char * key) noexcept;

	/**
	 * @brief Returns an object's string member, or an empty string (see member()).
	 * @param holder The value that should be an object.
	 * @param key The member name.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string stringMember (const Json::Value & holder, const char * key) noexcept;

	/**
	 * @brief Returns an object's boolean member, or a fallback (see member()).
	 * @param holder The value that should be an object.
	 * @param key The member name.
	 * @param fallback The value when absent or not a boolean.
	 * @return bool
	 */
	[[nodiscard]]
	bool boolMember (const Json::Value & holder, const char * key, bool fallback) noexcept;

	/**
	 * @brief Decodes an HTTP header value that may use the MCP Base64 sentinel (`=?base64?…?=`).
	 * @param value The header value.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string decodeHeaderValue (const std::string & value) noexcept;
}
