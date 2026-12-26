// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

// Single-file launcher. The linker embeds the signed application zip as a
// Mach-O section. Keep each launch isolated, including concurrent runs.
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

extern char **environ;
namespace fs = std::filesystem;

static int run(std::vector<std::string> args)
{
    std::vector<char *> argv;
    for (auto &arg : args) argv.push_back(arg.data());
    argv.push_back(nullptr);
    pid_t child;
    const int error = posix_spawn(&child, argv.front(), nullptr, nullptr, argv.data(), environ);
    if (error) {
        errno = error;
        std::perror(argv.front());
        return 1;
    }
    int status = 0;
    while (waitpid(child, &status, 0) < 0) {
        if (errno != EINTR) return 1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

static int launch(const fs::path &dir, int argc, char **argv)
{
    unsigned long size = 0;
    const auto data = getsectiondata(&_mh_execute_header, "__DATA", "__sshdesk", &size);
    if (!data || !size) return 1;
    const auto archive = dir / "app.zip";
    std::ofstream out(archive, std::ios::binary);
    out.write(reinterpret_cast<const char *>(data), size);
    out.close();
    if (!out || run({"/usr/bin/ditto", "-x", "-k", archive.string(), dir.string()})) return 1;
    fs::remove(archive);
    std::vector<std::string> args{(dir / "SshDesk.app/Contents/MacOS/SshDesk").string()};
    for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);
    return run(std::move(args));
}

int main(int argc, char **argv)
{
    auto pattern = (fs::temp_directory_path() / "sshdesk.XXXXXX").string();
    if (!mkdtemp(pattern.data())) {
        std::perror("mkdtemp");
        return 1;
    }
    int result = 1;
    try {
        result = launch(pattern, argc, argv);
    } catch (const std::exception &error) {
        std::fprintf(stderr, "%s\n", error.what());
    }
    std::error_code ec;
    fs::remove_all(pattern, ec);
    return result;
}
