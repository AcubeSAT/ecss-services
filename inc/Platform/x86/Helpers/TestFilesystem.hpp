#pragma once

#include "Helpers/Filesystem.hpp"

/**
 * Functions of the x86 file system that the tests call, in the place of a platform's start-up code and of the
 * FreeRTOS task that transfers files.
 */
namespace Filesystem {
	/**
	 * Possible errors returned while the file systems are registered
	 */
	enum class FileSystemInitializationError : uint8_t {
		FileSystemListIsFull = 0
	};

	/**
	 * Initializes all filesystems.
	 */
	etl::expected<void, FileSystemInitializationError> initializeFileSystems();

	/**
	 * Runs the copy and move operations that copyFile() and moveFile() queued, in the place of the FreeRTOS task
	 * that transfers files. Suspended operations stay queued.
	 */
	void runFileCopyTask();
} // namespace Filesystem
