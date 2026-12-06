#pragma once

#include "Helpers/Filesystem.hpp"

/**
 * Functions of the x86 file system that the tests call, in the place of a platform's start-up code and of the
 * FreeRTOS task that transfers files.
 */
namespace Filesystem {
	/**
	 * Registers the x86 file systems: "st23" on board and "remote" on the ground.
	 */
	void initializeFileSystems();

	/**
	 * Runs the copy and move operations that startFileCopyOperation() queued, in the place of the FreeRTOS task that
	 * transfers files. Suspended operations stay queued.
	 */
	void runFileCopyTask();
} // namespace Filesystem
