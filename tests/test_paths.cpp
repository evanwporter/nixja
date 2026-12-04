#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <unistd.h>

#include <nix/store/globals.hh>
#include <nix/store/store-open.hh>

#include "common.hpp"

namespace fs = std::filesystem;

TEST(Paths, NormalizeAndValidateProjectAndStorePaths) {
    nix::initLibStore(false);
    const auto store = nix::openStore("dummy://");
    char directory[] = "/tmp/nixja-paths-XXXXXX";
    ASSERT_NE(mkdtemp(directory), nullptr);
    const fs::path root = directory;
    const fs::path build = root / "build";
    fs::create_directory(build);
    std::ofstream(root / "input") << "input";

    auto source = normalize_path(root / "input", root, build, store);
    ASSERT_TRUE(source.has_value());
    EXPECT_EQ(*source, fs::path("../input"));
    EXPECT_TRUE(validate_input_path(*source, root, build, store).has_value());
    EXPECT_FALSE(normalize_path("../../outside", root, build, store).has_value());
    EXPECT_FALSE(validate_input_path("missing", root, build, store).has_value());
    EXPECT_TRUE(validate_output_path("../generated", root, build, store).has_value());

    const fs::path store_path = "/nix/store/00000000000000000000000000000000-example/file";
    auto normalized_store = normalize_path(store_path, root, build, store);
    ASSERT_TRUE(normalized_store.has_value());
    EXPECT_EQ(*normalized_store, store_path);
    EXPECT_FALSE(validate_output_path(*normalized_store, root, build, store).has_value());

    fs::create_symlink("/etc/passwd", root / "escaped");
    EXPECT_FALSE(validate_input_path("../escaped", root, build, store).has_value());
    EXPECT_FALSE(validate_output_path("../escaped", root, build, store).has_value());
    fs::create_symlink("missing-target", root / "dangling");
    EXPECT_FALSE(validate_output_path("../dangling", root, build, store).has_value());
    fs::remove_all(root);
}

TEST(Paths, NormalizationAndContainmentBoundaries) {
    nix::initLibStore(false);
    const auto store = nix::openStore("dummy://");
    const fs::path root = "/tmp/nixja project";
    const fs::path build = root / "build/nested";

    EXPECT_TRUE(is_within(root, root));
    EXPECT_TRUE(is_within(root / "build/../source file", root));
    EXPECT_FALSE(is_within("/tmp/nixja project-other/file", root));
    EXPECT_FALSE(is_within(root / "../outside", root));
    EXPECT_FALSE(normalize_path("", root, build, store));

    for (const auto& [input, expected] : std::vector<std::pair<fs::path, fs::path>> {
             { "./objects/../main.o", "main.o" },
             { "../../source file.cpp", "../../source file.cpp" },
             { root / "include/header.h", "../../include/header.h" },
             { build, "." },
         }) {
        SCOPED_TRACE(input.string());
        const auto actual = normalize_path(input, root, build, store);
        ASSERT_TRUE(actual.has_value());
        EXPECT_EQ(*actual, expected);
    }
    EXPECT_FALSE(normalize_path("../../../outside", root, build, store));
    EXPECT_FALSE(normalize_path("/tmp/nixja project-other/file", root, build, store));
}

TEST(Paths, ValidateSymlinkParentsAndSourceRootOutput) {
    nix::initLibStore(false);
    const auto store = nix::openStore("dummy://");
    char directory[] = "/tmp/nixja-paths-XXXXXX";
    ASSERT_NE(mkdtemp(directory), nullptr);
    const fs::path root = directory;
    const fs::path build = root / "build";
    fs::create_directory(build);
    fs::create_directory(root / "inside");
    std::ofstream(root / "inside/file with spaces") << "input";
    fs::create_directory_symlink("inside", root / "internal-link");
    fs::create_directory_symlink("/tmp", root / "external-link");

    EXPECT_TRUE(validate_input_path("../internal-link/file with spaces", root, build, store));
    EXPECT_TRUE(validate_output_path("../internal-link/new/nested file", root, build, store));
    EXPECT_FALSE(validate_output_path("../external-link/new-file", root, build, store));
    EXPECT_FALSE(validate_output_path("..", root, build, store));
    EXPECT_FALSE(validate_output_path("../../outside", root, build, store));
    fs::remove_all(root);
}
