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

	bool matchesSearchPattern(const etl::istring& name, const etl::istring& pattern) {
		size_t nameIndex = 0;
		size_t patternIndex = 0;
		size_t wildcardIndex = etl::istring::npos;
		size_t wildcardNameIndex = 0;
		while (nameIndex < name.size()) {
			if ((patternIndex < pattern.size()) && (pattern[patternIndex] == FileManagementService::Wildcard)) {
				wildcardIndex = patternIndex;
				wildcardNameIndex = nameIndex;
				patternIndex++;
			} else if ((patternIndex < pattern.size()) && (pattern[patternIndex] == name[nameIndex])) {
				nameIndex++;
				patternIndex++;
			} else if (wildcardIndex != etl::istring::npos) {
				wildcardNameIndex++;
				nameIndex = wildcardNameIndex;
				patternIndex = wildcardIndex + 1;
			} else {
				return false;
			}
		}
		while ((patternIndex < pattern.size()) && (pattern[patternIndex] == FileManagementService::Wildcard)) {
			patternIndex++;
		}
		return patternIndex == pattern.size();
	}

	bool isValidObjectName(const Filesystem::ObjectPath& name) {
		return not name.empty() && name.find('/') == Filesystem::ObjectPath::npos && name != "." && name != "..";
	}
} // namespace FilepathValidators
