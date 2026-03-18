#include <iostream>
#include <vector>
#include <string>
#include <cstring>
#include <unistd.h>
#include <sstream>
#include <sys/wait.h>
#include <sys/types.h>
#include <signal.h>
#include <algorithm>
using namespace std;
// Global variables for storing of PIDs
vector<pid_t> background_pids;  // speichert laufende Hintergrundprozesse
vector<pid_t> stopped_pids;     // speichert gestoppte Prozesse
int logout_attempts = 0;
pid_t fg_pid = -1; // PID of the foreground process

void parse_input(const string &input, vector<char *> &args, bool &wait4Child) {
    wait4Child = true; // waiting for ChildProcess by default
        istringstream iss(input);
        string token;
    while (iss >> token) {
        if (token == "&") {
            wait4Child = false; // the process will run in the background
        } else {
            args.push_back(strdup(token.c_str()));
        }
    }
    args.push_back(nullptr);
}

// handler for SIGCHLD, wenn ein Kindprozess endet
void handle_sigchld(int signum) {
    int saved_errno = errno;
    while (true) {
        int status;
        pid_t pid = waitpid(-1, &status, WNOHANG); // verhindert Zombi Prozesse
        if (pid <= 0) break;
        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            background_pids.erase(remove(background_pids.begin(), background_pids.end(), pid), background_pids.end());
            stopped_pids.erase(remove(stopped_pids.begin(), stopped_pids.end(), pid), stopped_pids.end());
        }
    }
    errno = saved_errno;
}

// SIGTSTP signal handler for the foreground process, wird gestoppt
void handle_sigtstp(int signum) {
    if (fg_pid > 0) { //Wenn pid existiert
        int result = kill(fg_pid, SIGTSTP); // Pause
        stopped_pids.push_back(fg_pid);
        cout << "\n[SIGTSTP: pid " << fg_pid << "]" << endl;
        fg_pid = -1; // Reset von PID Vordergrundprozesses
    }
}

// Setup signal handlers
void setup_signal_handlers() {
    struct sigaction sa;

    // SIGTSTP handler
    sa.sa_handler = handle_sigtstp;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGTSTP, &sa, nullptr) == -1) {
        perror("sigaction SIGTSTP");
        exit(EXIT_FAILURE);
    }

    // SIGCHLD handler
    sa.sa_handler = handle_sigchld;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    if (sigaction(SIGCHLD, &sa, nullptr) == -1) {
        perror("sigaction SIGCHLD");
        exit(EXIT_FAILURE);
    }
}


void handle_command(const string &inputStr, vector<char *> &args, bool &waitForChildProcess) {
    args.clear();
    parse_input(inputStr, args, waitForChildProcess);
    if (args.empty() || args[0] == nullptr) {
        return;
    }

    pid_t c_pid = fork();
    if (c_pid == -1) {
        perror("fork");
        exit(EXIT_FAILURE);
    } else if (c_pid > 0) {
        if (waitForChildProcess) {
            fg_pid = c_pid;
            /* WUNTRACED gibt an, dass waitpid zurückkehren soll, wenn der Kindprozess in den Zustand "gestoppt" wechselt. Dies ist notwendig, um Signale wie SIGTSTP, die beim Drücken von Ctrl + Z gesendet werden, zu verarbeiten.
            Wenn der Kindprozess mit Ctrl + Z gestoppt wurde, kehrt der Aufruf von waitpid zurück, und die Shell kann dieses Ereignis verarbeiten (z.B. die PID des Prozesses zur Liste der gestoppten Prozesse hinzufügen)*/
            waitpid(c_pid, nullptr, WUNTRACED);

            

            fg_pid = -1;

        } else {
            background_pids.push_back(c_pid);
                cout << "[Hintergrund: " << c_pid << "]" << endl;
        }
    } else {
        setpgid(0, 0); //  Set a new process group for the child process
        if (execvp(args[0], args.data()) == -1) {
                cerr << "Process error." << endl;
            exit(EXIT_FAILURE);
        }
    }

    for (char *arg : args) {
        free(arg);
    }
}

// Stop a process
void stop_process(pid_t pid) {
    if (kill(pid, SIGTSTP) == -1) { //Sendet Stopp-Signal an beliebigen Prozess
        perror("kill");
    } else {
        stopped_pids.push_back(pid);
            cout << "[SIGTSTP: pid " << pid << "]" << endl;
    }
}

// Continue a process
void cont_process(pid_t pid) {
    if (kill(pid, SIGCONT) == -1) { //Setzt einen gestoppten Prozess fort
        perror("kill");
    } else {
        stopped_pids.erase(remove(stopped_pids.begin(), stopped_pids.end(), pid), stopped_pids.end());
            cout << "[SIGCONT: pid " << pid << "]" << endl;
    }
}

void terminate_all_background_processes() {
    for (const auto &pid : background_pids) {
        if (kill(pid, SIGTERM) == -1) {
            perror("kill");
        } else {
            waitpid(pid, nullptr, 0);
        }
    }
    background_pids.clear();
    stopped_pids.clear();
}

int main() {
    setup_signal_handlers();

    cout << "Welcome to myshell!" << endl;

    string inputStr;
    vector<char *> args;
    bool waitForChildProcess;

    while (true) {
        cout << "$ ";
        getline(cin, inputStr);

        if (inputStr == "logout") {
            if (!background_pids.empty()) {
                if (logout_attempts == 0) {
                    cout << "logout nicht möglich. Es laufen noch Prozesse im Hintergrund mit den PIDs: ";
                    for (const auto &pid : background_pids) {
                        cout << pid << " ";
                    }
                    cout << endl;
                    logout_attempts++;
                } else {
                    terminate_all_background_processes();
                    cout << "Alle Hintergrundprozesse wurden beendet. Shell wird jetzt beendet." << endl;
                    return 0;
                }
            } else {
                cout << "Wollen Sie die Shell wirklich beenden (J/N)? ";
                string confirmation;
                getline(cin, confirmation);
                if (confirmation == "J" || confirmation == "j") {
                    return 0;
                }
            }
            continue;
        }

        if (inputStr.substr(0, 5) == "stop ") {
            pid_t pid = stoi(inputStr.substr(5));
            stop_process(pid);
            continue;
        }

        if (inputStr.substr(0, 5) == "cont ") {
            pid_t pid = stoi(inputStr.substr(5));
            cont_process(pid);
            continue;
        }

        handle_command(inputStr, args, waitForChildProcess);
    }
}
