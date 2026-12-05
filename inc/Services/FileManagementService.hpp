#ifndef ECSS_SERVICES_FILEMANAGEMENTSERVICE_HPP
#define ECSS_SERVICES_FILEMANAGEMENTSERVICE_HPP

#include "Helpers/Filesystem.hpp"
#include "Service.hpp"
#include "etl/string_utilities.h"

/**
 * Implementation of ST[23] file management service
 *
 * ECSS 6.23 & 8.23
 *
 * @ingroup Services
 *
 * The filesystem of the satellite will be structured, meaning files are stored in within directories. For more info
 * check DDJF_OBSW.
 * @note The wildcard character is set to be '*'.
 * @note The "null terminator" between two variables with dynamic length is '0'
 *
 * @ingroup services
 *
 */
class FileManagementService : public Service {
public:
	inline static constexpr uint8_t ServiceType = 23;

	/**
     * The wildcard character accepted by the service
     */
	inline static constexpr char Wildcard = '*';

	/**
	 * The maximum possible size of a file, in bytes.
	 */
	inline static constexpr size_t MaxPossibleFileSizeBytes = 4096;

	enum MessageType : uint8_t {
		CreateFile = 1,
		DeleteFile = 2,
		ReportAttributes = 3,
		CreateAttributesReport = 4,
		LockFile = 5,
		UnlockFile = 6,
		FindFiles = 7,
		FoundFilesReport = 8,
		CreateDirectory = 9,
		DeleteDirectory = 10,
		RenameDirectory = 11,
		ReportSummaryDirectory = 12,
		SummaryDirectoryReport = 13,
		CopyFile = 14,
		MoveFile = 15,
		SuspendFileCopyOperation = 16,
		ResumeFileCopyOperation = 17,
		AbortFileCopyOperation = 18,
		SuspendFileCopyOperationInPath = 19,
		ResumeFileCopyOperationInPath = 20,
		AbortFileCopyOperationInPath = 21,
		EnablePeriodicReportingOfFileCopy = 22,
		FileCopyStatusReport = 23,
		DisablePeriodicReportingOfFileCopy = 24
	};

	FileManagementService() {
		serviceType = ServiceType;
	}

	/**
     * TC[23,1] Create a file at the provided repository path, give it the provided file name and file size
     * Checks done prior to creating a file:
     * - The size of the file is below the maximum allowed file size
     * - The path is valid, meaning it leads to an existing repository
     * - The repository's path and file's name do not contain a wildcard
     * - The file does not already exist
     * - The object type at the repository path is nothing but a directory (LFS_TYPE_DIR)
     * - The object path size is less than ECSSMaxStringSize
     *
     * @note Apart from the above checks, the _maximum file size_ telecommand argument is currently ignored.
     */
	void createFile(Message& message);

	/**
     * TC[23,2] Delete the file at the provided repository path, with the provided file name
     * Checks done prior to deleting a file:
     * - The path is valid, meaning it leads to an existing file
     * - The repository's path and file's name do not contain a wildcard
     * - The object type at the repository path is nothing but a directory (LFS_TYPE_REG)
     * - The object path size is less than ECSSMaxStringSize
     */
	void deleteFile(Message& message);

	/**
     * TC[23,3] Report attributes of a file at the provided repository path and file name
     * Checks done prior to reporting a file:
     * - The path is valid, meaning it leads to an existing file
     * - The repository's path and file's name do not contain a wildcard
     * - The object type at the repository path is nothing but a directory (LFS_TYPE_REG)
     * - The object path size is less than ECSSMaxStringSize
     */
	void reportAttributes(Message& message);

	/**
     * TM[23,4] Create a report with the attributes from a file at the provided object path
     */
	void fileAttributeReport(const Filesystem::ObjectPath& repositoryPath, const Filesystem::ObjectPath& fileName, const Filesystem::Attributes& attributes);

	/**
	 * TC[23,5] Lock a file at the provided repository path and file name.
	 * Checks done prior to locking a file:
	 * - The path is valid, meaning it leads to an existing file
	 * - The repository's path and file's name do not contain a wildcard
	 */
	void lockFile(Message& message);

	/**
	 * TC[23,6] Unlock a file at the provided repository path and file name.
	 * Checks done prior to unlocking a file:
	 * - The path is valid, meaning it leads to an existing file
	 * - The repository's path and file's name do not contain a wildcard
	 */
	void unlockFile(Message& message);

	/**
	 * TC[23,7] Find a file at the provided repository and directory path,
	 * that matches the provided search pattern.
	 * Checks done prior to finding a file:
	 * - The repository's path does not contain a wildcard
	 * - The repository's path leads to a directory
	 * - The search pattern is valid
	 * The search covers the files directly in the repository, as Filesystem::findFiles() declares.
	 * A search that finds more files than Filesystem::MaxFoundFiles, or more than one TM[23,8] of ECSSMaxMessageSize
	 * holds, is rejected. ECSS 5.4.11.3.2b rejects only responses longer than the largest CCSDS packet.
	 * @param message A TC[23,7] message containing the repository path and the search pattern
	 */
	void findFiles(Message& message);

	/**
	 * TM[23,8] Create a report containing the full paths of all files found by TC[23,7] find a file.
	 * @param repositoryPath The repository path of the TC[23,7] request, without leading or trailing slashes.
	 * @param searchPattern The search pattern of the TC[23,7] request.
	 * @param foundFiles Collection of absolute paths for every file that matched the search pattern.
	 */
	void foundFilesReport(const Filesystem::ObjectPath& repositoryPath, const Filesystem::ObjectPath& searchPattern, const Filesystem::FoundFiles& foundFiles);

	/**
     * TC[23,9] Create a directory on the filesystem
     */
	void createDirectory(Message& message);

	/**
     * TC[23,10] Delete a directory from the filesystem
     */
	void deleteDirectory(Message& message);

	/**
	 * TC[23,11] Rename a directory
	 * Checks done prior to renaming a directory:
	 * - The repository's path and the directory names do not contain a wildcard
	 * - The repository's path leads to a directory
	 * - The old directory name is a valid object name that leads to a directory in the repository
	 * - The new directory name is a valid object name that no object in the repository has
	 */
	void renameDirectory(Message& message);

	/**
	 * TC[23,12] Summary-report the content of a repository/directory.
	 * Only reports direct children.
	 * A repository with more objects than Filesystem::MaxDirectoryNotifications, or more than one TM[23,13] of
	 * ECSSMaxMessageSize holds, is rejected. ECSS 5.4.11.3.2b rejects only responses longer than the largest CCSDS
	 * packet.
	 */
	void reportSummaryDirectory(Message& message);

	/**
	 * TM[23,13] Create a report with the content of a repository/directory.
	 * @param repositoryPath The repository path of the TC[23,12] request, without leading or trailing slashes.
	 * @param summary The objects that the filesystem found in the repository.
	 */
	void summaryDirectoryReport(const Filesystem::ObjectPath& repositoryPath, const Filesystem::DirectoryContentSummary& summary);

	/**
	 * Ask the FS for the available unallocated memory and return it.
	 * 
	 * @return uint32_t The bytes of available unallocated memory 
	 */
	uint32_t getUnallocatedMemory();

	/**
	 * It is responsible to call the suitable function that executes a tele-command packet. The source of that packet
	 * is the ground station.
	 *
	 * @note This function is called from the main execute() that is defined in the file MessageParser.hpp
	 * @param message Contains the necessary parameters to call the suitable subservice
	 */
	void execute(Message& message);

private:
	using ObjectPath = Filesystem::ObjectPath;
	using Path = Filesystem::Path;

	/**
	 * Returns the full filesystem path for an object given the repository path and the file path
	 * @param repositoryPath The repository path
	 * @param filePath The file path
	 * @return The full path, where the repository path and file path are separated by a single '/' (slash)
	 *
	 * @note All leading and trailing slashes are removed from the repositoryPath and filePath objects.
	 */
	inline static Path getFullPath(ObjectPath& repositoryPath, ObjectPath& filePath) {
		etl::trim_from_left(repositoryPath, "/");
		etl::trim_from_right(repositoryPath, "/");

		etl::trim_from_left(filePath, "/");
		etl::trim_from_right(filePath, "/");

		Path fullPath = ("");
		fullPath.append(repositoryPath);
		fullPath.append("/");
		fullPath.append(filePath);
		return fullPath;
	}

	/**
	 * Returns the trimmed filesystem path for a repository.
	 * @param repositoryPath The repository path; leading and trailing slashes are removed in-place.
	 * @return The trimmed repository path as a full Path string.
	 */
	static Path getRepositoryPath(ObjectPath& repositoryPath) {
		trim_from_left(repositoryPath, "/");
		trim_from_right(repositoryPath, "/");
		Path path = ("");
		path.append(repositoryPath);
		return path;
	}
};

#endif //ECSS_SERVICES_FILEMANAGEMENTSERVICE_HPP
