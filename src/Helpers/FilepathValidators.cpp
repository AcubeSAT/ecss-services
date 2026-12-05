#include "Helpers/FilepathValidators.hpp"

namespace FilepathValidators {
	etl::optional<size_t> findWildcardPosition(const Filesystem::Path& path) {
		auto wildcardPosition = path.find(FileManagementService::Wildcard, 0);

		if (wildcardPosition == Filesystem::Path::npos) {
			return {};
		}

		return wildcardPosition;
	}

	etl::expected<void, FilePatternError> validateSearchPattern(const Filesystem::ObjectPath& pattern) {
		if (pattern.empty()) {
			return etl::unexpected(FilePatternError::EmptyPattern);
		}

		if (pattern.find('/') != Filesystem::ObjectPath::npos) {
			return etl::unexpected(FilePatternError::IllegalCharacter);
		}

		return {};
	}
} // namespace FilepathValidators
