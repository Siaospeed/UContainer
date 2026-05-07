#ifndef UCONTAINER_TERMINAL_STATE_GUARD_H_
#define UCONTAINER_TERMINAL_STATE_GUARD_H_

#include <termios.h>
#include <unistd.h>

class TerminalStateGuard {
public:
    TerminalStateGuard() {
        is_tty = isatty(STDIN_FILENO);
        if (is_tty) {
            tcgetattr(STDIN_FILENO, &old_tio_);
            new_tio_ = old_tio_;
            cfmakeraw(&new_tio_);
            tcsetattr(STDIN_FILENO, TCSANOW, &new_tio_);
        }
    }

    ~TerminalStateGuard() {
        if (is_tty) {
            tcsetattr(STDIN_FILENO, TCSANOW, &old_tio_);
        }
    }

    TerminalStateGuard(const TerminalStateGuard&) = delete;
    TerminalStateGuard& operator=(const TerminalStateGuard&) = delete;

private:
    termios old_tio_;
    termios new_tio_;
    bool is_tty = false;
};

#endif // !UCONTAINER_TERMINAL_STATE_GUARD_H_
