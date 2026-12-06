#pragma once

#include <etl/vector.h>

#include "ECSS_Definitions.hpp"
#include "Helpers/Filesystem.hpp"

/**
 * The file systems that the x86 file copy subservice can access, which ECSS 6.23.5.1a asks to declare. Each of them
 * can be the source and the target of a copy.
 */
namespace Filesystem {

	/**
	 * Where a file system is: on board and local, on board and remote, or on the ground
	 */
	enum class FileSystemKind : uint8_t {
		OnboardLocal,
		OnboardRemote,
		GroundRemote
	};

	/**
	 * A file system that the file copy subservice can access. The paths of its objects start with its prefix.
	 */
	struct FileSystemDescriptor {
		Path prefix;
		FileSystemKind kind;
	};

	/**
	 * The file systems that registerFileSystem() registered
	 */
	inline etl::vector<FileSystemDescriptor, ECSSMaxRegisteredFileSystems> fileSystems{}; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

	/**
	 * Registers a filesystem descriptor. Returns false if the registry is full.
	 */
	inline bool registerFileSystem(const FileSystemDescriptor& fs) {
		if (fileSystems.full()) {
			return false;
		}
		fileSystems.push_back(fs);
		return true;
	}

	/**
	 * Finds the first registered filesystem whose prefix is a repository path that holds @p repoPath.
	 * @return The matching descriptor, or nullptr if no registered filesystem covers the path.
	 */
	inline const FileSystemDescriptor* findFileSystemForPath(const Path& repoPath) {
		for (const auto& fs : fileSystems) {
			if (isInRepository(repoPath, fs.prefix)) {
				return &fs;
			}
		}
		return nullptr;
	}
} // namespace Filesystem
