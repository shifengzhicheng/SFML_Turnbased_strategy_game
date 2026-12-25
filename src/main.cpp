#include <iostream>
#include "Game.h"
#include "SimulationRunner.h"

#include <filesystem>

int runWindow(Game&);

int main(int argc, char* argv[]) try
{
    const CliOptions options = parseCliOptions(argc, argv);

    if (options.trainPolicies) {
        return runPolicyTrainingCommand(options);
    }
    if (options.simulate) {
        return runSimulationCommand(options);
    }

    // Finder, a shell and an IDE can all start the game in different directories.
    if (argc > 0) {
        auto root = std::filesystem::weakly_canonical(argv[0]).parent_path();
#ifdef __APPLE__
        root = root.parent_path() / "Resources";
#endif
        std::filesystem::current_path(root);
    }
    Game game;
    game.quickMatch = options.quickMatch;
    game.easyAI = true; // First launch uses the relaxed opponent. O toggles standard play.
    return runWindow(game);
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
