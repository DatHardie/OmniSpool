// Stand-in for esptool in tests
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#if defined(__unix__) || defined(__APPLE__)
#include <csignal>
#include <unistd.h>
#endif

int main(int argc, char **argv)
{
    if (const char *path = std::getenv("FAKE_ESPTOOL_ARGS")) {
        if (FILE *f = std::fopen(path, "wb")) {
            for (int i = 1; i < argc; ++i)
                std::fprintf(f, "%s\n", argv[i]);
            std::fclose(f);
        }
    }
    const char *mode = std::getenv("FAKE_ESPTOOL_MODE");
    if (mode && std::strcmp(mode, "quiet") == 0)
        return 3;
#if defined(__unix__) || defined(__APPLE__)
    if (mode && std::strcmp(mode, "stubborn") == 0)
        std::signal(SIGTERM, SIG_IGN);
    // As esptool: the parent passes the end on
    if (mode && std::strcmp(mode, "two") == 0) {
        static pid_t child = fork();
        if (child == 0) {
            sleep(60);
            return 0;
        }
        std::signal(SIGTERM, [](int) {
            kill(child, SIGTERM);
            _exit(1);
        });
        if (FILE *f = std::fopen(std::getenv("FAKE_ESPTOOL_CHILD"), "wb")) {
            std::fprintf(f, "%d", int(child));
            std::fclose(f);
        }
        sleep(60);
        return 0;
    }
#endif
    if (mode && (std::strcmp(mode, "hang") == 0 || std::strcmp(mode, "stubborn") == 0)) { // a stuck tool
        std::this_thread::sleep_for(std::chrono::seconds(60));
        return 0;
    }
    std::printf("esptool v5.7.0\nConnecting....\n");
    std::fflush(stdout);
    // Error output as esptool 5.7.0 prints it
    if (mode && std::strcmp(mode, "fail") == 0) {
        std::fprintf(stderr, "\nERROR: A fatal error occurred: Could not open /dev/OMNISPOOL_TEST_NO_PORT, "
                             "the port is busy or doesn't exist.\n\nHint: Check if the port is "
                             "correct and ESP connected\n\n");
        return 2;
    }
    if (mode && std::strcmp(mode, "no-boot") == 0) {
        std::printf("......................................\n");
        std::fprintf(stderr, "\nA fatal error occurred: Failed to connect to ESP32: Wrong boot mode detected (0x13)! "
                             "The chip needs to be in download mode.\n");
        return 2;
    }
    if (mode && std::strcmp(mode, "broken-off") == 0) {
        std::printf("Writing at 0x00001000 [===>                          ]  10.0%% 100/1024 bytes...\n");
        std::fprintf(stderr, "\nERROR: A fatal error occurred: Serial data stream stopped\n");
        return 2;
    }
#if defined(__unix__) || defined(__APPLE__)
    if (mode && std::strcmp(mode, "ctrl-c") == 0) { // as in a terminal: both get it
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        kill(getppid(), SIGINT);
        std::signal(SIGINT, SIG_DFL);
        raise(SIGINT);
    }
#endif
    // Fails at 115200 baud only (Nano, old loader)
    if (mode && std::strcmp(mode, "fail-115200") == 0) {
        for (int i = 1; i < argc; ++i) {
            if (std::strcmp(argv[i], "115200") == 0) {
                std::printf("avrdude error: programmer is not responding\n\navrdude done.  Thank you.\n");
                return 1;
            }
        }
    }
    if (mode && std::strcmp(mode, "plain") == 0) {
        std::printf("Something else went wrong\n");
        return 1;
    }
    // Non-terminal progress lines, one via \r
    std::printf("Writing at 0x00000000 [                              ]   0.0%% 0/1024 bytes...\n");
    std::printf("Writing at 0x00000200 [===============>              ]  50.0%% 512/1024 bytes...\r");
    std::printf("Writing at 0x00000400 [==============================] 100.0%% 1024/1024 bytes...\n");
    std::printf("Wrote 1024 bytes at 0x00000000 in 0.1 seconds.\nHash of data verified.\n\n"
                "Hard resetting via RTS pin...\n");
    return 0;
}
