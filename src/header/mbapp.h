#ifndef Microbiome_Application_h
#define Microbiome_Application_h

#include "appConfig.h"
#include "simulation.h"
#include "result.h"

#include <functional>
#include <iostream>
#include <string>
#include <vector>

/**
 * The MicrobiomeApplication class is the main class for the Microbiome application.
 * @author Daniel McCoy Stephenson
 */
class MicrobiomeApplication {
    public:
        MicrobiomeApplication();
        // For tests: a smaller config, and somewhere other than stdout to print to.
        MicrobiomeApplication(AppConfig config, std::ostream& out);
        // Runs the configured simulations and prints their result(s); true on success.
        // With the colony scenario enabled it grows one BranchingColony instead.
        bool run();
        void setRecordPath(std::string recordPath);
        std::vector<Result> getResults() const;
    private:
        std::string recordPath; // empty unless started with --record <path>
        AppConfig config;
        std::ostream* out;
        std::vector<Result> results;
        void printResultAverages();
        void runColonyScenario();
};

/**
 * The console app (mb_app) without its main(), so the test suite can run it:
 * parses argc/argv (`--record <path.usda>`, `--seed <N>`, `--colony <poor|rich>`,
 * which enables the branching-colony scenario), seeds rand(), runs
 * a MicrobiomeApplication with `config` and returns the exit status (2 with a
 * usage message on `err` for any other arguments; 1 with the reason on `err` if
 * the `--record` path cannot be written, which is checked before anything runs,
 * or if the run fails). `onStarted` is called once the arguments are accepted
 * and before any simulation runs; main() sends its usage report from there, so
 * the tests, whose callbacks never do, report nothing.
 */
int runConsoleApp(int argc, char** argv, std::ostream& out, std::ostream& err,
                  AppConfig config = AppConfig(), const std::function<void()>& onStarted = nullptr);

#endif
