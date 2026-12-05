#include "Helpers/Filesystem.hpp"
#include <filesystem>
#include <fstream>
#include <system_error>

#include "Helpers/FilepathValidators.hpp"

/**
 * Implementation of a filesystem using C++'s standard library for x86 file access.
 *
 * (Un)locking is implemented by setting the _write_ permission on a file.
 */
namespace Filesystem {
	namespace fs = std::filesystem;

	etl::optional<FileCreationError> createFile(const Path& path) {
		if (getNodeType(path)) {
			return FileCreationError::FileAlreadyExists;
		}

		std::ofstream file(path.data());

		file.flush();
		file.close();

		return etl::nullopt;
	}

	etl::optional<FileDeletionError> deleteFile(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return FileDeletionError::FileDoesNotExist;
		}

		if (nodeType.value() != NodeType::File) {
			return FileDeletionError::PathLeadsToDirectory;
		}

		if (getFileLockStatus(path) == FileLockStatus::Locked) {
			return FileDeletionError::FileIsLocked;
		}

		bool successfulFileDeletion = fs::remove(path.data());

		if (successfulFileDeletion) {
			return etl::nullopt;
		} else {
			return FileDeletionError::UnknownError;
		}
	}

	etl::optional<NodeType> getNodeType(const Path& path) {
		switch (fs::status(path.data()).type()) {
			case fs::file_type::regular:
				return NodeType::File;
			case fs::file_type::directory:
				return NodeType::Directory;
			default:
				return etl::nullopt;
		}
	}

	FileLockStatus getFileLockStatus(const Path& path) {
		fs::perms permissions = fs::status(path.data()).permissions();

		if ((permissions & fs::perms::owner_write) == fs::perms::none) {
			return FileLockStatus::Locked;
		}

		return FileLockStatus::Unlocked;
	}

	etl::expected<void, FilePermissionModificationError> lockFile(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return etl::unexpected(FilePermissionModificationError::FileDoesNotExist);
		}

		if (nodeType.value() != NodeType::File) {
			return etl::unexpected(FilePermissionModificationError::PathLeadsToDirectory);
		}

		fs::perms permissions = fs::status(path.data()).permissions();

		auto newPermissions = permissions & ~fs::perms::owner_write;

		std::error_code ec;
		fs::permissions(path.data(), newPermissions, ec);
		if (ec) {
			return etl::unexpected(FilePermissionModificationError::FilePermissionModificationFailed);
		}

		return {};
	}

	etl::expected<void, FilePermissionModificationError> unlockFile(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return etl::unexpected(FilePermissionModificationError::FileDoesNotExist);
		}

		if (nodeType.value() != NodeType::File) {
			return etl::unexpected(FilePermissionModificationError::PathLeadsToDirectory);
		}

		fs::perms permissions = fs::status(path.data()).permissions();

		auto newPermissions = permissions | fs::perms::owner_write;

		std::error_code ec;
		fs::permissions(path.data(), newPermissions, ec);
		if (ec) {
			return etl::unexpected(FilePermissionModificationError::FilePermissionModificationFailed);
		}

		return {};
	}

	etl::optional<FileSearchError> findFiles(const Path& repositoryPath, const ObjectPath& searchPattern, FoundFiles& foundFiles) {
		try {
			if (not fs::is_directory(repositoryPath.data())) {
				return FileSearchError::DirectoryDoesNotExist;
			}

			for (const auto& entry : fs::directory_iterator(repositoryPath.data())) {
				if (not entry.is_regular_file()) {
					continue;
				}
				const std::string fileName = entry.path().filename().string();
				if (fileName.size() > ObjectPathSize) {
					return FileSearchError::UnknownError;
				}
				if (FilepathValidators::matchesSearchPattern(ObjectPath(fileName.c_str()), searchPattern)) {
					if (foundFiles.paths.full()) {
						foundFiles.isTruncated = true;
						break;
					}
					foundFiles.paths.emplace_back(entry.path().string().c_str());
				}
			}
		} catch ([[maybe_unused]] const fs::filesystem_error& e) {
			return FileSearchError::UnknownError;
		}
		return {};
	}

	etl::result<Attributes, FileAttributeError> getFileAttributes(const Path& path) {
		Attributes attributes;

		auto nodeType = getNodeType(path);
		if (not nodeType) {
			return FileAttributeError::FileDoesNotExist;
		}

		if (nodeType.value() != NodeType::File) {
			return FileAttributeError::PathLeadsToDirectory;
		}

		attributes.sizeInBytes = fs::file_size(path.data());
		attributes.isLocked = getFileLockStatus(path) == FileLockStatus::Locked;

		return attributes;
	}

	etl::optional<DirectoryCreationError> createDirectory(const Path& path) {
		if (getNodeType(path)) {
			return DirectoryCreationError::DirectoryAlreadyExists;
		}

		fs::create_directory(path.data());

		return etl::nullopt;
	}

	etl::optional<DirectoryDeletionError> deleteDirectory(const Path& path) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType) {
			return DirectoryDeletionError::DirectoryDoesNotExist;
		}

		if (not fs::is_empty(path.data())) {
			return DirectoryDeletionError::DirectoryIsNotEmpty;
		}

		bool successfulFileDeletion = fs::remove(path.data());

		if (successfulFileDeletion) {
			return etl::nullopt;
		} else {
			return DirectoryDeletionError::UnknownError;
		}
	}

	etl::expected<void, FileReadError> readFile(const Path& path, FileOffset offset, FileDataLength fileDataLength,
	                                            etl::span<uint8_t> buffer) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType or nodeType.value() != NodeType::File) {
			return etl::unexpected(FileReadError::FileNotFound);
		}

		if ((fs::status(path.data()).permissions() & fs::perms::owner_read) == fs::perms::none) {
			return etl::unexpected(FileReadError::ReadError);
		}

		if (fileDataLength > buffer.size()) {
			return etl::unexpected(FileReadError::InvalidBufferSize);
		}

		std::error_code errorCode;
		const auto fileSize = fs::file_size(path.data(), errorCode);
		if (errorCode) {
			return etl::unexpected(FileReadError::UnknownError);
		}

		if (static_cast<uint64_t>(offset) + fileDataLength > fileSize) {
			return etl::unexpected(FileReadError::InvalidOffset);
		}

		std::ifstream file(path.data(), std::ios::binary);
		if (not file) {
			return etl::unexpected(FileReadError::ReadError);
		}

		file.seekg(offset);
		file.read(reinterpret_cast<char*>(buffer.data()), fileDataLength); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
		if (not file) {
			return etl::unexpected(FileReadError::ReadError);
		}

		return {};
	}

	etl::expected<void, FileWriteError> writeFile(const Path& path, FileOffset offset, FileDataLength fileDataLength,
	                                              const etl::span<const uint8_t> buffer) {
		etl::optional<NodeType> nodeType = getNodeType(path);
		if (not nodeType or nodeType.value() != NodeType::File) {
			return etl::unexpected(FileWriteError::FileNotFound);
		}

		if (getFileLockStatus(path) == FileLockStatus::Locked) {
			return etl::unexpected(FileWriteError::WriteError);
		}

		if (fileDataLength > buffer.size()) {
			return etl::unexpected(FileWriteError::InvalidBufferSize);
		}

		std::error_code errorCode;
		const auto fileSize = fs::file_size(path.data(), errorCode);
		if (errorCode) {
			return etl::unexpected(FileWriteError::UnknownError);
		}

		if (offset > fileSize) {
			return etl::unexpected(FileWriteError::InvalidOffset);
		}

		std::fstream file(path.data(), std::ios::binary | std::ios::in | std::ios::out);
		if (not file) {
			return etl::unexpected(FileWriteError::WriteError);
		}

		file.seekp(offset);
		file.write(reinterpret_cast<const char*>(buffer.data()), fileDataLength); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
		file.flush();
		if (not file) {
			return etl::unexpected(FileWriteError::WriteError);
		}

		return {};
	}

	etl::expected<void, DirectoryRenameError> renameDirectory(const Path& oldPath, const Path& newPath) {
		if (const etl::optional<NodeType> nodeType = getNodeType(oldPath); not nodeType) {
			return etl::unexpected(DirectoryRenameError::DirectoryDoesNotExist);
		}

		try {
			for (const auto& entry: fs::recursive_directory_iterator(oldPath.data())) {
				const std::string entryPath = entry.path().string();
				if (entryPath.size() > FullPathSize) {
					return etl::unexpected(DirectoryRenameError::UnknownError);
				}
				if (entry.is_regular_file() && FileLockStatus::Locked == getFileLockStatus(entryPath.c_str())) {
					return etl::unexpected(DirectoryRenameError::DirectoryContainsLockedFile);
				}
			}
		} catch ([[maybe_unused]] const fs::filesystem_error& e) {
			return etl::unexpected(DirectoryRenameError::UnknownError);
		}

		std::error_code ec;
		fs::rename(oldPath.data(), newPath.data(), ec);
		if (ec) {
			return etl::unexpected(DirectoryRenameError::UnknownError);
		}

		return {};
	}

	etl::optional<ReportDirectorySummaryError> reportDirectorySummary(const Path& path, DirectoryContentSummary& summary) {
		if (not getNodeType(path)) {
			return ReportDirectorySummaryError::DirectoryDoesNotExist;
		}

		try {
			for (const auto& entry : fs::directory_iterator(path.data())) {
				if (summary.notifications.full()) {
					summary.isTruncated = true;
					break;
				}
				const std::string objectName = entry.path().filename().string();
				if (objectName.size() > ObjectPathSize) {
					return ReportDirectorySummaryError::UnknownError;
				}
				summary.notifications.push_back({(entry.is_directory() ? NodeType::Directory : NodeType::File), objectName.c_str()});
			}
		} catch ([[maybe_unused]] const fs::filesystem_error& e) {
			return ReportDirectorySummaryError::UnknownError;
		}

		return {};
	}

	uint32_t getUnallocatedMemory() {
		// Dummy value for use during testing
		return 42U;
	}
} // namespace Filesystem
