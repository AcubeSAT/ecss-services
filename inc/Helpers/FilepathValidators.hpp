#pragma once

#include <cstdint>
#include <etl/optional.h>
#include "Services/FileManagementService.hpp"
#include "etl/String.hpp"

namespace FilepathValidators {
	/**
     * If a wildcard is encountered, then it returns its position in the string (starting from 0).
     * @param path The path passed as a String.
     * @return Optionally, the position of the wildcard.
     */
	etl::optional<size_t> findWildcardPosition(const Filesystem::Path& path);

	/**
	 * Checks that a name is the name of one object in a repository: it is not empty, "." or "..", and has no '/'.
	 * @param name The object name passed as a String.
	 * @return true if the name is valid, false otherwise.
	 */
	bool isValidObjectName(const Filesystem::ObjectPath& name);
} //namespace FilepathValidators
