#include "Helpers/FilepathValidators.hpp"
#include "catch2/catch_all.hpp"

/**
 * Checks whether an object name matches a search pattern
 */
static bool matches(const char* name, const char* pattern) {
	return FilepathValidators::matchesSearchPattern(Filesystem::ObjectPath(name), Filesystem::ObjectPath(pattern));
}

TEST_CASE("Search pattern validation") {
	using FilepathValidators::FilePatternError;
	using FilepathValidators::validateSearchPattern;

	SECTION("A pattern can hold the characters of an object name") {
		CHECK(validateSearchPattern(Filesystem::ObjectPath("a?b<c>*")).has_value());
	}

	SECTION("An empty pattern is invalid") {
		const auto result = validateSearchPattern(Filesystem::ObjectPath(""));
		REQUIRE_FALSE(result.has_value());
		CHECK(result.error() == FilePatternError::EmptyPattern);
	}

	SECTION("A pattern with a '/' is invalid") {
		const auto result = validateSearchPattern(Filesystem::ObjectPath("directory/file*"));
		REQUIRE_FALSE(result.has_value());
		CHECK(result.error() == FilePatternError::IllegalCharacter);
	}
}

TEST_CASE("Search pattern matching") {
	SECTION("A pattern without a wildcard matches only the same name") {
		CHECK(matches("file1.txt", "file1.txt"));
		CHECK_FALSE(matches("file1.txt", "file2.txt"));
		CHECK_FALSE(matches("fil", "file"));
		CHECK_FALSE(matches("file", "fil"));
	}

	SECTION("A wildcard matches no characters") {
		CHECK(matches("file", "file*"));
		CHECK(matches("file", "*file"));
		CHECK(matches("file", "fi*le"));
		CHECK(matches("file", "file**"));
	}

	SECTION("A wildcard matches any characters") {
		CHECK(matches("file1.txt", "file*"));
		CHECK(matches("testfile1.png", "test*.png"));
		CHECK(matches("aab", "*ab"));
		CHECK(matches("abcbd", "a*b*d"));
	}

	SECTION("A pattern matches the whole name") {
		CHECK_FALSE(matches("file1.txt.bak", "*.txt"));
		CHECK_FALSE(matches("abcbc", "a*b*d"));
		CHECK_FALSE(matches("fil", "file*"));
	}

	SECTION("Letters match in the same case only") {
		CHECK_FALSE(matches("File1.txt", "file*"));
	}
}
