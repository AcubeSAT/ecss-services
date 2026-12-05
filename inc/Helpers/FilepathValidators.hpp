#pragma once

#include <cstdint>
#include <etl/optional.h>
#include "Services/FileManagementService.hpp"

namespace FilepathValidators {

	/**
	 * Errors returned when a search pattern fails validation
	 */
	enum class FilePatternError : uint8_t {
		EmptyPattern = 0,    ///< The provided pattern string is empty
		IllegalCharacter = 1 ///< The pattern contains a '/', which can't be part of an object name
	};

	/**
     * If a wildcard is encountered, then it returns its position in the string (starting from 0).
     * @param path The path passed as a String.
     * @return Optionally, the position of the wildcard.
     */
	etl::optional<size_t> findWildcardPosition(const Filesystem::Path& path);

	/**
	 * Validates the input search pattern. If the pattern is empty, or contains a '/', an appropriate error is returned.
	 * Every other character can be part of an object name, so a pattern can hold it.
	 * @param pattern the pattern to validate.
	 * @return an error if the pattern is invalid, nothing otherwise.
	 */
	etl::expected<void, FilePatternError> validateSearchPattern(const Filesystem::ObjectPath& pattern);

	/**
	 * Checks whether an object name matches a search pattern. The wildcard '*' matches any sequence of characters,
	 * including none, and every other character matches itself. This is the search of TC[23,7], which ECSS 6.23.4.4c
	 * asks to declare.
	 * @param name The object name.
	 * @param pattern The search pattern.
	 * @return true if the name matches the pattern, false otherwise.
	 */
	bool matchesSearchPattern(const etl::istring& name, const etl::istring& pattern);

	/**
	 * Checks that a name is the name of one object in a repository: it is not empty, "." or "..", and has no '/'.
	 * @param name The object name passed as a String.
	 * @return true if the name is valid, false otherwise.
	 */
	bool isValidObjectName(const Filesystem::ObjectPath& name);
} //namespace FilepathValidators
