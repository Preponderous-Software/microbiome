#define CATCH_CONFIG_MAIN  // This tells Catch to provide a main() - only do this in one cpp file
#include "lib/catch2.hpp"

// Include the necessary headers from the project
#include "../src/header/appConfig.h"
#include "../src/header/simulation.h"
#include "../src/header/result.h"
#include "../src/header/microorganism.h"
#include "../src/header/microbiome.h"
#include "../src/header/logger.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

// AppConfig Tests
TEST_CASE("AppConfig setters and getters work correctly", "[appconfig]") {
    AppConfig config;

    // Set values
    config.setEnvironmentSize(10);
    config.setEntityFactor(5);
    config.setMaxTicks(100);
    config.setTickLengthInSeconds(1);
    config.setNumSimulations(5);
    config.setSimulationOutputEnabled(true);

    // Verify values
    REQUIRE(config.getEnvironmentSize() == 10);
    REQUIRE(config.getEntityFactor() == 5);
    REQUIRE(config.getMaxTicks() == 100);
    REQUIRE(config.getTickLengthInSeconds() == 1);
    REQUIRE(config.getNumSimulations() == 5);
    REQUIRE(config.isSimulationOutputEnabled() == true);
}

// The console app runs on an unmodified AppConfig, so these defaults are what `mb_app` simulates.
TEST_CASE("AppConfig defaults describe the console app's simulations", "[appconfig]") {
    AppConfig config;

    REQUIRE(config.getEnvironmentSize() == 10);
    REQUIRE(config.getEntityFactor() == 10);
    // 0 runs each simulation until every microorganism is dead
    REQUIRE(config.getMaxTicks() == 0);
    // 0 runs ticks back to back with no sleep in between
    REQUIRE(config.getTickLengthInSeconds() == 0);
    REQUIRE(config.getNumSimulations() == 10);
    REQUIRE(config.isSimulationOutputEnabled() == true);
}

// Microorganism Tests
TEST_CASE("Microorganism energy consumption", "[microorganism]") {
    Microorganism microorganism(0, "Test Microorganism");
    microorganism.setEnergy(10);
    
    REQUIRE(microorganism.getEnergy() == 10);
    
    int energyBefore = microorganism.getEnergy();
    int metabolicRate = microorganism.getMetabolicRate();
    microorganism.metabolize();
    
    REQUIRE(microorganism.getEnergy() == energyBefore - metabolicRate);
}

TEST_CASE("Microorganism times moved counter", "[microorganism]") {
    Microorganism microorganism(0, "Test Microorganism");
    
    REQUIRE(microorganism.getTimesMoved() == 0);
    
    microorganism.incrementTimesMoved();
    REQUIRE(microorganism.getTimesMoved() == 1);
    
    microorganism.incrementTimesMoved();
    REQUIRE(microorganism.getTimesMoved() == 2);
}

TEST_CASE("Microorganism times eaten counter", "[microorganism]") {
    Microorganism microorganism(0, "Test Microorganism");
    
    REQUIRE(microorganism.getTimesEaten() == 0);
    
    microorganism.incrementTimesEaten();
    REQUIRE(microorganism.getTimesEaten() == 1);
    
    microorganism.incrementTimesEaten();
    REQUIRE(microorganism.getTimesEaten() == 2);
}

TEST_CASE("Microorganism is dead once its energy reaches zero", "[microorganism]") {
    Microorganism microorganism(0, "Test Microorganism");

    microorganism.setEnergy(1);
    REQUIRE(microorganism.isDead() == false);

    microorganism.setEnergy(0);
    REQUIRE(microorganism.isDead() == true);

    microorganism.setEnergy(-3);
    REQUIRE(microorganism.isDead() == true);
}

TEST_CASE("Metabolizing past the last unit of energy kills a microorganism", "[microorganism]") {
    Microorganism microorganism(0, "Test Microorganism");
    microorganism.setEnergy(5);
    microorganism.setMetabolicRate(3);

    REQUIRE(microorganism.getMetabolicRate() == 3);

    microorganism.metabolize();
    REQUIRE(microorganism.getEnergy() == 2);
    REQUIRE(microorganism.isDead() == false);

    // energy is not clamped, so it overshoots below zero rather than stopping at it.
    microorganism.metabolize();
    REQUIRE(microorganism.getEnergy() == -1);
    REQUIRE(microorganism.isDead() == true);
}

TEST_CASE("A new microorganism starts alive with energy and metabolic rate in range", "[microorganism]") {
    // both are drawn from rand() at construction, so check the bounds over many draws.
    for (int i = 0; i < 200; i++) {
        Microorganism microorganism(i, "Test Microorganism");

        REQUIRE(microorganism.getEnergy() >= 101);
        REQUIRE(microorganism.getEnergy() <= 1000);
        REQUIRE(microorganism.getMetabolicRate() >= 1);
        REQUIRE(microorganism.getMetabolicRate() <= 4);
        REQUIRE(microorganism.isDead() == false);
    }
}

// MicroorganismFactory Tests
TEST_CASE("MicroorganismFactory creates microorganisms with incremented IDs", "[factory]") {
    MicroorganismFactory factory;
    
    Microorganism microorganism1 = factory.createMicroorganism();
    REQUIRE(microorganism1.getId() == 0);
    
    Microorganism microorganism2 = factory.createMicroorganism();
    REQUIRE(microorganism2.getId() == 1);
    
    Microorganism microorganism3 = factory.createMicroorganism();
    REQUIRE(microorganism3.getId() == 2);
}

// Microbiome Tests
// Shared fixture setup (id/size/entityFactor/name/Microbiome construction) is factored via
// SECTIONs: Catch2 re-runs the TEST_CASE body once per SECTION, so each still gets a fresh,
// isolated Microbiome instance.
TEST_CASE("Microbiome entity tracking and lifecycle", "[microbiome]") {
    int id = 0;
    int size = 10;
    int entityFactor = 5;
    std::string name = "Test Microbiome";
    Microbiome microbiome(id, name, size, entityFactor);

    SECTION("creation results in correct entity count") {
        int numEntitiesInEnvironment = microbiome.getNumEntities();
        int numTrackedMicroorganisms = microbiome.getMicroorganisms().size();

        REQUIRE(numEntitiesInEnvironment == numTrackedMicroorganisms);
    }

    SECTION("can add and remove microorganisms") {
        // Create microorganism
        MicroorganismFactory factory;
        Microorganism microorganism = factory.createMicroorganism();

        // Add microorganism to microbiome
        microbiome.addMicroorganism(microorganism);

        // Verify presence
        REQUIRE(microbiome.isMicroorganismPresent(microorganism.getId()) == true);

        // Remove microorganism from microbiome
        microbiome.removeMicroorganism(microorganism.getId());

        // Verify absence
        REQUIRE(microbiome.isMicroorganismPresent(microorganism.getId()) == false);

        // Verify that microorganism is no longer in the microorganisms vector
        std::vector<Microorganism*> microorganisms = microbiome.getMicroorganisms();
        bool microorganismFound = false;
        for (Microorganism* m : microorganisms) {
            if (m->getId() == microorganism.getId()) {
                microorganismFound = true;
            }
        }
        REQUIRE(microorganismFound == false);
    }

    SECTION("removing an unknown id leaves the population unchanged") {
        size_t populationBefore = microbiome.getMicroorganisms().size();

        microbiome.removeMicroorganism(999);

        REQUIRE(microbiome.getMicroorganisms().size() == populationBefore);
        REQUIRE(microbiome.getNumEntities() == (int) populationBefore);
    }
}

// The population is size x entityFactor, not size x size x entityFactor: a 4x4 grid with an
// entity factor of 3 starts with 12 microorganisms.
TEST_CASE("A new microbiome places size x entityFactor living microorganisms on the grid", "[microbiome]") {
    int size = 4;
    int entityFactor = 3;
    Microbiome microbiome(0, "Test Microbiome", size, entityFactor);

    std::vector<Microorganism*> microorganisms = microbiome.getMicroorganisms();
    REQUIRE(microorganisms.size() == 12);
    REQUIRE(microbiome.getNumEntities() == 12);
    REQUIRE(microbiome.getNumAliveMicroorganisms() == 12);
    REQUIRE(microbiome.getNumDeadMicroorganisms() == 0);
    REQUIRE(microbiome.getBiomatter().empty());

    // ids are handed out in creation order starting from 0
    for (size_t i = 0; i < microorganisms.size(); i++) {
        REQUIRE(microorganisms[i]->getId() == (int) i);
        REQUIRE(microbiome.isMicroorganismPresent((int) i));
    }
    REQUIRE_FALSE(microbiome.isMicroorganismPresent(12));
}

// env-lib-cpp reports a missing location by throwing std::runtime_error by value, so a caller can
// catch it as `const std::exception&` like every other error in this codebase. Pins from before
// env-lib-cpp's throw-by-value fix threw a heap-allocated pointer, which no such handler caught.
TEST_CASE("Looking up a location off the microbiome's grid throws std::runtime_error by value", "[microbiome]") {
    Microbiome microbiome(0, "Test Microbiome", 3, 1);

    REQUIRE_THROWS_AS(microbiome.getGrid()->getLocationByCoordinates(3, 0), std::runtime_error);
    REQUIRE_THROWS_AS(microbiome.getGrid()->getLocationByCoordinates(0, -1), std::runtime_error);
    REQUIRE_THROWS_AS(microbiome.getGrid()->getLocation("no-such-location"), std::runtime_error);
}

// addMicroorganism() tracks a microorganism without placing it on the grid, which is exactly the
// state purgeMicroorganismsNotInEnvironment() exists to clean up. The stray's id (999) is far past
// the ids the constructor hands out (0-2), so it can't collide with one already on the grid.
TEST_CASE("Purging drops tracked microorganisms that are not on the grid", "[microbiome]") {
    int id = 0;
    int size = 3;
    int entityFactor = 1;
    std::string name = "Test Microbiome";
    Microbiome microbiome(id, name, size, entityFactor);
    size_t populationOnGrid = microbiome.getMicroorganisms().size();

    microbiome.addMicroorganism(Microorganism(999, "stray"));
    REQUIRE(microbiome.isMicroorganismPresent(999) == true);
    REQUIRE(microbiome.getMicroorganisms().size() == populationOnGrid + 1);
    REQUIRE(microbiome.getNumEntities() == (int) populationOnGrid);

    microbiome.purgeMicroorganismsNotInEnvironment();

    REQUIRE(microbiome.isMicroorganismPresent(999) == false);
    REQUIRE(microbiome.getMicroorganisms().size() == populationOnGrid);
    for (int microorganismId = 0; microorganismId < (int) populationOnGrid; microorganismId++) {
        REQUIRE(microbiome.isMicroorganismPresent(microorganismId) == true);
    }
}

// The living count reads each tracked microorganism's energy, while the dead count only tallies
// deaths processed during a tick, so a tracked microorganism that has no energy left counts as
// neither.
TEST_CASE("Living count excludes tracked microorganisms with no energy left", "[microbiome]") {
    int id = 0;
    int size = 2;
    int entityFactor = 1;
    std::string name = "Test Microbiome";
    Microbiome microbiome(id, name, size, entityFactor);
    REQUIRE(microbiome.getNumAliveMicroorganisms() == 2);

    Microorganism exhausted(998, "exhausted");
    exhausted.setEnergy(0);
    microbiome.addMicroorganism(exhausted);

    Microorganism healthy(999, "healthy");
    healthy.setEnergy(5);
    microbiome.addMicroorganism(healthy);

    REQUIRE(microbiome.getMicroorganisms().size() == 4);
    REQUIRE(microbiome.getNumAliveMicroorganisms() == 3);
    REQUIRE(microbiome.getNumDeadMicroorganisms() == 0);
}

TEST_CASE("Microorganism reproduction increases the population", "[microbiome]") {
    int id = 0;
    int size = 3;
    int entityFactor = 1;
    std::string name = "Test Microbiome";
    Microbiome microbiome(id, name, size, entityFactor);

    size_t populationBefore = microbiome.getMicroorganisms().size();

    // give one microorganism enough energy to reproduce this tick; the
    // maximum single-tick metabolic cost (4) can't bring it back under the
    // reproduction threshold (900), so reproduction is guaranteed to occur.
    microbiome.getMicroorganisms()[0]->setEnergy(950);

    microbiome.initiateMicroorganismMovement();

    REQUIRE(microbiome.getMicroorganisms().size() > populationBefore);
}

// A 2x2 grid holds two microorganisms and gives every location two neighbours, so a parent always
// has somewhere to place its daughter. Neither organism can forage (nothing has died, so there is
// no biomatter), which leaves metabolism and fission as the only changes to their energy.
TEST_CASE("Binary fission splits the parent's remaining energy between two daughters", "[microbiome]") {
    int id = 0;
    int size = 2;
    int entityFactor = 1;
    std::string name = "Test Microbiome";
    Microbiome microbiome(id, name, size, entityFactor);

    std::vector<Microorganism*> microorganisms = microbiome.getMicroorganisms();
    REQUIRE(microorganisms.size() == 2);
    Microorganism* parent = microorganisms[0];
    Microorganism* bystander = microorganisms[1];
    bystander->setMetabolicRate(1);
    bystander->setEnergy(500);

    SECTION("each daughter receives half of what is left after the fission cost") {
        parent->setMetabolicRate(2);
        parent->setEnergy(950);

        microbiome.initiateMicroorganismMovement();

        std::vector<Microorganism*> after = microbiome.getMicroorganisms();
        REQUIRE(after.size() == 3);
        REQUIRE(microbiome.getNumEntities() == 3);
        // 950 - 2 (metabolism) = 948; (948 - 100 fission cost) / 2 = 424
        REQUIRE(parent->getEnergy() == 424);
        REQUIRE(bystander->getEnergy() == 499);

        Microorganism* daughter = after[2];
        // entity ids continue on from the size x entityFactor initial population
        REQUIRE(daughter->getId() == 2);
        REQUIRE(daughter->getMetabolicRate() == 2);
        // the daughter is appended to the population mid-tick, so it moves and metabolizes in
        // the same tick it was created in: 424 - 2 = 422
        REQUIRE(daughter->getTimesMoved() == 1);
        REQUIRE(daughter->getEnergy() == 422);
    }

    SECTION("an organism at exactly the threshold after metabolizing divides") {
        parent->setMetabolicRate(1);
        parent->setEnergy(901);

        microbiome.initiateMicroorganismMovement();

        REQUIRE(microbiome.getMicroorganisms().size() == 3);
        // (900 - 100) / 2 = 400
        REQUIRE(parent->getEnergy() == 400);
    }

    SECTION("an organism one unit below the threshold after metabolizing does not divide") {
        parent->setMetabolicRate(1);
        parent->setEnergy(900);

        microbiome.initiateMicroorganismMovement();

        REQUIRE(microbiome.getMicroorganisms().size() == 2);
        REQUIRE(parent->getEnergy() == 899);
    }
}

// On a 1x1 grid nothing can move or divide (there are no adjacent locations), so the parent keeps
// every unit of energy and the population is unchanged however much energy it holds.
TEST_CASE("Binary fission needs an adjacent location for the daughter", "[microbiome]") {
    Microbiome microbiome(0, "Test Microbiome", 1, 1);
    Microorganism* microorganism = microbiome.getMicroorganisms()[0];
    microorganism->setMetabolicRate(1);
    microorganism->setEnergy(1000);

    microbiome.initiateMicroorganismMovement();

    REQUIRE(microbiome.getMicroorganisms().size() == 1);
    REQUIRE(microorganism->getEnergy() == 999);
}

TEST_CASE("Death produces forageable biomatter", "[microbiome]") {
    int id = 0;
    int size = 3;
    int entityFactor = 1;
    std::string name = "Test Microbiome";
    Microbiome microbiome(id, name, size, entityFactor);

    std::vector<Microorganism*> microorganisms = microbiome.getMicroorganisms();
    size_t populationSize = microorganisms.size();
    for (Microorganism* microorganism : microorganisms) {
        // low enough that any metabolic rate (1-4) kills it this tick
        microorganism->setEnergy(1);
    }

    microbiome.initiateMicroorganismMovement();

    REQUIRE(microbiome.getNumAliveMicroorganisms() == 0);
    REQUIRE(microbiome.getNumDeadMicroorganisms() == (int) populationSize);
    // the population's energy didn't just vanish - it should still be
    // recoverable as biomatter in the environment.
    REQUIRE(microbiome.getTotalEnergy() > 0);
}

// On a 1x1 grid nothing moves, so the only change this tick is the first microorganism's death.
// The yield is a fixed constant rather than anything derived from the dead organism (see #30).
TEST_CASE("Biomatter left by a death takes the next free entity id and a fixed yield", "[microbiome][biomatter]") {
    Microbiome microbiome(0, "Test Microbiome", 1, 2);
    std::vector<Microorganism*> microorganisms = microbiome.getMicroorganisms();
    REQUIRE(microorganisms.size() == 2);
    microorganisms[0]->setMetabolicRate(1);
    microorganisms[0]->setEnergy(1);
    // the survivor stays well below the reproduction threshold
    microorganisms[1]->setMetabolicRate(1);
    microorganisms[1]->setEnergy(500);

    microbiome.initiateMicroorganismMovement();

    std::vector<Biomatter*> biomatter = microbiome.getBiomatter();
    REQUIRE(biomatter.size() == 1);
    // ids 0 and 1 belong to the initial population, so the biomatter is entity 2
    REQUIRE(biomatter[0]->getId() == 2);
    // the dead organism had no energy left, yet 60 units appear; the survivor forages 1 of
    // them (its metabolic rate) later in the same tick
    REQUIRE(biomatter[0]->getEnergy() == 59);
    REQUIRE(microorganisms[1]->getEnergy() == 500);
    REQUIRE(microbiome.getNumDeadMicroorganisms() == 1);
}

// On a 1x1 grid there are no adjacent locations, so nothing moves and every entity shares the
// single location. Microorganisms are processed in creation order, so the first one's death
// leaves biomatter where the second one then forages it within the same tick.
TEST_CASE("Microorganisms forage biomatter at their location", "[microbiome][biomatter]") {
    int id = 0;
    int size = 1;
    int entityFactor = 2;
    std::string name = "Test Microbiome";
    Microbiome microbiome(id, name, size, entityFactor);

    std::vector<Microorganism*> microorganisms = microbiome.getMicroorganisms();
    REQUIRE(microorganisms.size() == 2);
    Microorganism* dying = microorganisms[0];
    Microorganism* forager = microorganisms[1];
    dying->setMetabolicRate(1);
    dying->setEnergy(1);
    forager->setMetabolicRate(3);
    forager->setEnergy(500);

    microbiome.initiateMicroorganismMovement();

    SECTION("foraging replaces the energy spent metabolizing that tick") {
        REQUIRE(microbiome.getMicroorganisms().size() == 1);
        REQUIRE(forager->getEnergy() == 500);
        REQUIRE(forager->getTimesEaten() == 1);
        REQUIRE(microbiome.getBiomatter().size() == 1);
    }

    SECTION("each tick depletes the biomatter by the forager's metabolic rate") {
        Biomatter* biomatter = microbiome.getBiomatter()[0];
        int biomatterEnergyBefore = biomatter->getEnergy();

        microbiome.initiateMicroorganismMovement();

        REQUIRE(biomatter->getEnergy() == biomatterEnergyBefore - 3);
        REQUIRE(forager->getEnergy() == 500);
        REQUIRE(forager->getTimesEaten() == 2);
        REQUIRE(microbiome.getTotalEnergy() == forager->getEnergy() + biomatter->getEnergy());
    }

    SECTION("depleted biomatter is removed from the environment") {
        microbiome.getBiomatter()[0]->setEnergy(0);

        microbiome.initiateMicroorganismMovement();

        REQUIRE(microbiome.getBiomatter().empty());
        REQUIRE(microbiome.getNumEntities() == 1);
        // there was nothing left to forage, so the forager only paid its metabolic cost
        REQUIRE(forager->getEnergy() == 497);
        REQUIRE(forager->getTimesEaten() == 1);
    }

    SECTION("foraging takes no more than the biomatter has left") {
        microbiome.getBiomatter()[0]->setEnergy(2);

        microbiome.initiateMicroorganismMovement();

        // 500 - 3 (metabolism) + 2 (all that was left, not the full metabolic rate of 3) = 499
        REQUIRE(forager->getEnergy() == 499);
        REQUIRE(forager->getTimesEaten() == 2);
        // foraging emptied it, so it is purged at the end of the same tick
        REQUIRE(microbiome.getBiomatter().empty());
        REQUIRE(microbiome.getNumEntities() == 1);
    }

    SECTION("a microorganism that dies this tick does not forage") {
        Biomatter* biomatter = microbiome.getBiomatter()[0];
        int biomatterEnergyBefore = biomatter->getEnergy();
        forager->setEnergy(3);

        microbiome.initiateMicroorganismMovement();

        // death is processed before foraging, so the existing biomatter is untouched and the
        // dead organism's own biomatter joins it on the same location
        REQUIRE(biomatter->getEnergy() == biomatterEnergyBefore);
        REQUIRE(microbiome.getBiomatter().size() == 2);
        REQUIRE(microbiome.getMicroorganisms().empty());
        REQUIRE(microbiome.getNumDeadMicroorganisms() == 2);
        REQUIRE(microbiome.getNumEntities() == 2);
    }
}

// Movement Tests
// Energies stay well below the reproduction threshold and above any metabolic cost, so no
// organism divides or dies and the only change to the grid is each one taking a single step.
TEST_CASE("Each living microorganism steps to an orthogonally adjacent location every tick", "[microbiome][movement]") {
    int id = 0;
    int size = 5;
    int entityFactor = 1;
    std::string name = "Test Microbiome";
    Microbiome microbiome(id, name, size, entityFactor);

    std::vector<Microorganism*> microorganisms = microbiome.getMicroorganisms();
    REQUIRE(microorganisms.size() == 5);
    for (Microorganism* microorganism : microorganisms) {
        microorganism->setMetabolicRate(1);
        microorganism->setEnergy(500);
    }

    for (int tick = 1; tick <= 3; tick++) {
        std::vector<std::pair<int, int>> before;
        for (Microorganism* microorganism : microorganisms) {
            Location& location = microbiome.getGrid()->getLocation(microorganism->getLocationId());
            before.push_back({location.getX(), location.getY()});
        }

        microbiome.initiateMicroorganismMovement();

        REQUIRE(microbiome.getMicroorganisms().size() == 5);
        for (size_t i = 0; i < microorganisms.size(); i++) {
            Location& location = microbiome.getGrid()->getLocation(microorganisms[i]->getLocationId());
            int distance = std::abs(location.getX() - before[i].first) + std::abs(location.getY() - before[i].second);
            REQUIRE(distance == 1);
            REQUIRE(microorganisms[i]->getTimesMoved() == tick);
        }
    }
}

// A microorganism is put back on the same location before every tick, and every location it steps to
// is collected. Uniformly at random among its neighbours, 200 trials reach all of them with
// overwhelming probability, so the collected set is exactly the in-grid neighbourhood: two for a
// corner, three for an edge and four for the interior, with nothing off the grid. All three
// organisms stay well below the reproduction threshold and above any metabolic cost, so no
// biomatter appears to bias the walk.
TEST_CASE("Microorganisms only step to orthogonal neighbours that are on the grid", "[microbiome][movement]") {
    Microbiome microbiome(0, "Test Microbiome", 3, 1);
    std::vector<Microorganism*> microorganisms = microbiome.getMicroorganisms();
    REQUIRE(microorganisms.size() == 3);
    for (Microorganism* microorganism : microorganisms) {
        microorganism->setMetabolicRate(1);
    }
    Microorganism* mover = microorganisms[0];

    auto destinationsFrom = [&](int x, int y) {
        std::set<std::pair<int, int>> destinations;
        Location& start = microbiome.getGrid()->getLocationByCoordinates(x, y);
        for (int trial = 0; trial < 200; trial++) {
            for (Microorganism* microorganism : microorganisms) {
                microorganism->setEnergy(500);
            }
            microbiome.moveEntityToNewLocation(mover->getId(), start.getId());

            microbiome.initiateMicroorganismMovement();

            Location& location = microbiome.getGrid()->getLocation(mover->getLocationId());
            destinations.insert({location.getX(), location.getY()});
        }
        REQUIRE(microbiome.getMicroorganisms().size() == 3);
        REQUIRE(microbiome.getBiomatter().empty());
        return destinations;
    };

    SECTION("a corner has two neighbours") {
        REQUIRE(destinationsFrom(0, 0) == std::set<std::pair<int, int>>{{1, 0}, {0, 1}});
        REQUIRE(destinationsFrom(2, 2) == std::set<std::pair<int, int>>{{1, 2}, {2, 1}});
    }

    SECTION("an edge has three neighbours") {
        REQUIRE(destinationsFrom(1, 0) == std::set<std::pair<int, int>>{{0, 0}, {2, 0}, {1, 1}});
        REQUIRE(destinationsFrom(2, 1) == std::set<std::pair<int, int>>{{2, 0}, {2, 2}, {1, 1}});
    }

    SECTION("the interior has four neighbours") {
        REQUIRE(destinationsFrom(1, 1) == std::set<std::pair<int, int>>{{1, 0}, {0, 1}, {2, 1}, {1, 2}});
    }
}

// On a 2x2 grid every location has exactly two neighbors, so a microorganism placed next to the
// biomatter has a 1 in 2 chance of stepping onto it under a uniform random walk. With chemotaxis
// it heads for the biomatter 80% of the time and picks uniformly otherwise, landing on it ~90% of
// the time; the threshold below sits far from both, so it separates them for any seed.
TEST_CASE("Chemotaxis biases movement toward adjacent biomatter", "[microbiome][movement][biomatter]") {
    int id = 0;
    int size = 2;
    int entityFactor = 1;
    std::string name = "Test Microbiome";
    Microbiome microbiome(id, name, size, entityFactor);

    std::vector<Microorganism*> microorganisms = microbiome.getMicroorganisms();
    REQUIRE(microorganisms.size() == 2);
    Microorganism* dying = microorganisms[0];
    Microorganism* mover = microorganisms[1];
    dying->setMetabolicRate(1);
    dying->setEnergy(1);
    mover->setMetabolicRate(1);
    mover->setEnergy(500);

    microbiome.initiateMicroorganismMovement();
    REQUIRE(microbiome.getBiomatter().size() == 1);
    Biomatter* biomatter = microbiome.getBiomatter()[0];
    Location& biomatterLocation = microbiome.getGrid()->getLocation(biomatter->getLocationId());
    Location& start = microbiome.getGrid()->getLocationByCoordinates(1 - biomatterLocation.getX(), biomatterLocation.getY());

    int trials = 400;
    int stepsOntoBiomatter = 0;
    for (int trial = 0; trial < trials; trial++) {
        microbiome.moveEntityToNewLocation(mover->getId(), start.getId());
        mover->setEnergy(500);
        biomatter->setEnergy(60);

        microbiome.initiateMicroorganismMovement();

        if (mover->getLocationId() == biomatterLocation.getId()) {
            stepsOntoBiomatter++;
        }
    }

    REQUIRE(stepsOntoBiomatter * 4 > trials * 3);
}

TEST_CASE("Microbiome total energy is clamped at zero", "[microbiome]") {
    int id = 0;
    int size = 3;
    int entityFactor = 1;
    std::string name = "Test Microbiome";
    Microbiome microbiome(id, name, size, entityFactor);

    for (Microorganism* microorganism : microbiome.getMicroorganisms()) {
        microorganism->setEnergy(-100);
    }

    REQUIRE(microbiome.getTotalEnergy() == 0);
}

// Console representation Tests
// Each cell is printed as " <glyph> ", one grid row per line, between two borders of
// 3 x size '=' characters, with a blank line before the first border and after the last.
namespace {

std::string renderConsole(Microbiome& microbiome) {
    std::ostringstream captured;
    std::streambuf* original = std::cout.rdbuf(captured.rdbuf());
    microbiome.printConsoleRepresentation();
    std::cout.rdbuf(original);
    return captured.str();
}

std::string singleCellFrame(const std::string& glyph) {
    return "\n===\n " + glyph + " \n===\n\n";
}

}

TEST_CASE("Console representation draws a bordered row per grid row", "[microbiome][console]") {
    // an entity factor of 0 leaves the 3x3 grid empty
    Microbiome microbiome(0, "Test Microbiome", 3, 0);

    REQUIRE(renderConsole(microbiome) ==
            "\n=========\n"
            "         \n"
            "         \n"
            "         \n"
            "=========\n\n");
}

// A 1x1 grid holds a single cell, so the frame is fully determined by that cell's glyph.
TEST_CASE("Console representation glyphs reflect each microorganism's state", "[microbiome][console]") {
    Microbiome microbiome(0, "Test Microbiome", 1, 1);
    Microorganism* microorganism = microbiome.getMicroorganisms()[0];
    microorganism->setEnergy(500);

    SECTION("a microorganism that has never foraged is drawn as o") {
        REQUIRE(renderConsole(microbiome) == singleCellFrame("o"));
    }

    SECTION("a microorganism that has foraged is drawn as +") {
        microorganism->incrementTimesEaten();
        REQUIRE(renderConsole(microbiome) == singleCellFrame("+"));
    }

    SECTION("a microorganism below 10 energy is drawn as !, even if it has foraged") {
        microorganism->incrementTimesEaten();
        microorganism->setEnergy(9);
        REQUIRE(renderConsole(microbiome) == singleCellFrame("!"));
    }

    SECTION("a microorganism with exactly 10 energy is not yet drawn as dying") {
        microorganism->setEnergy(10);
        REQUIRE(renderConsole(microbiome) == singleCellFrame("o"));
    }

    SECTION("the biomatter left by a death is drawn as .") {
        microorganism->setMetabolicRate(1);
        microorganism->setEnergy(1);
        microbiome.initiateMicroorganismMovement();

        REQUIRE(microbiome.getMicroorganisms().empty());
        REQUIRE(renderConsole(microbiome) == singleCellFrame("."));
    }
}

// Biomatter Tests
TEST_CASE("Biomatter energy and depletion", "[biomatter]") {
    Biomatter biomatter(0, "Test Biomatter", 60);

    REQUIRE(biomatter.getEnergy() == 60);
    REQUIRE(biomatter.isDepleted() == false);

    biomatter.setEnergy(1);
    REQUIRE(biomatter.getEnergy() == 1);
    REQUIRE(biomatter.isDepleted() == false);

    biomatter.setEnergy(0);
    REQUIRE(biomatter.isDepleted() == true);

    biomatter.setEnergy(-5);
    REQUIRE(biomatter.isDepleted() == true);
}

// Simulation Tests
TEST_CASE("Simulation creation", "[simulation]") {
    AppConfig config;
    int id = 0;
    std::string name = "Test Simulation";
    Simulation simulation(&config, id, name);

    // a freshly constructed simulation has not run yet, and is populated with one
    // microorganism per (environment size x entity factor).
    REQUIRE(simulation.getTicksElapsed() == 0);
    REQUIRE(simulation.getSurvivingMicroorganisms() == config.getEnvironmentSize() * config.getEntityFactor());
    REQUIRE(simulation.getDeadMicroorganisms() == 0);
    // a microorganism is dead once its energy reaches zero, so every survivor
    // carries at least one unit of energy.
    REQUIRE(simulation.getEnergy() >= simulation.getSurvivingMicroorganisms());
}

// Shared fixture setup (config + Simulation construction + run()) is factored via SECTIONs:
// Catch2 re-runs the TEST_CASE body once per SECTION, so each still gets a fresh, isolated
// Simulation instance.
TEST_CASE("Simulation runs and produces consistent results", "[simulation]") {
    AppConfig config;
    config.setTickLengthInSeconds(0);
    config.setSimulationOutputEnabled(false);
    config.setMaxTicks(10);  // Set a small number of ticks for faster testing

    int id = 0;
    std::string name = "Test Simulation";
    Simulation simulation(&config, id, name);

    simulation.run();

    SECTION("ticks elapsed reaches configured maximum") {
        REQUIRE(simulation.getTicksElapsed() >= config.getMaxTicks());
    }

    SECTION("Result mirrors Simulation state") {
        Result result = Result(&simulation);

        REQUIRE(result.getSurvivingMicroorganisms() == simulation.getSurvivingMicroorganisms());
        REQUIRE(result.getDeadMicroorganisms() == simulation.getDeadMicroorganisms());
        REQUIRE(result.getEnergy() == simulation.getEnergy());
        REQUIRE(result.getTicksElapsed() == simulation.getTicksElapsed());
    }

    SECTION("Result prints each field under a header") {
        Result result = Result(&simulation);

        std::ostringstream captured;
        std::streambuf* original = std::cout.rdbuf(captured.rdbuf());
        result.print();
        std::cout.rdbuf(original);

        std::ostringstream expected;
        expected << "=== Simulation Result ===\n"
                 << "Surviving Microorganisms: " << result.getSurvivingMicroorganisms() << "\n"
                 << "Dead Microorganisms: " << result.getDeadMicroorganisms() << "\n"
                 << "Total Energy: " << result.getEnergy() << "\n"
                 << "Ticks elapsed: " << result.getTicksElapsed() << "\n";
        REQUIRE(captured.str() == expected.str());
    }
}

// An entity factor of 0 leaves the grid empty, so the population is extinct from the start and
// every count and energy total below is fully determined.
namespace {

AppConfig emptyEnvironmentConfig(int maxTicks) {
    AppConfig config;
    config.setEnvironmentSize(4);
    config.setEntityFactor(0);
    config.setMaxTicks(maxTicks);
    config.setTickLengthInSeconds(0);
    config.setSimulationOutputEnabled(false);
    return config;
}

std::string captureRunningStats(Simulation& simulation) {
    std::ostringstream captured;
    std::streambuf* original = std::cout.rdbuf(captured.rdbuf());
    simulation.printRunningStats();
    std::cout.rdbuf(original);
    return captured.str();
}

}

TEST_CASE("Simulation stops once every microorganism is dead", "[simulation]") {
    SECTION("before reaching the configured maximum") {
        AppConfig config = emptyEnvironmentConfig(100);
        Simulation simulation(&config, 0, "Test Simulation");

        simulation.run();

        // the extinction check runs after the tick is counted, so one tick still elapses
        REQUIRE(simulation.getTicksElapsed() == 1);
        REQUIRE(simulation.getSurvivingMicroorganisms() == 0);
    }

    SECTION("when no maximum is configured") {
        AppConfig config = emptyEnvironmentConfig(0);
        Simulation simulation(&config, 0, "Test Simulation");

        simulation.run();

        REQUIRE(simulation.getTicksElapsed() == 1);
    }

    // The console app's own configuration: a populated grid and no tick ceiling, so run() only
    // returns once the population has died out.
    SECTION("for a populated microbiome when no maximum is configured") {
        AppConfig config;
        config.setSimulationOutputEnabled(false);
        Simulation simulation(&config, 0, "Test Simulation");
        REQUIRE(simulation.getSurvivingMicroorganisms() > 0);

        simulation.run();

        REQUIRE(simulation.getSurvivingMicroorganisms() == 0);
        REQUIRE(simulation.getTicksElapsed() > 0);
    }
}

TEST_CASE("Simulation running stats report the microbiome and tick progress", "[simulation]") {
    SECTION("ticks are shown against the maximum when one is configured") {
        AppConfig config = emptyEnvironmentConfig(100);
        Simulation simulation(&config, 0, "Test Simulation");

        REQUIRE(captureRunningStats(simulation) ==
                "Name: Test Simulation\n"
                "Size: 4x4\n"
                "Microorganisms: 0\n"
                "Dead Microorganisms: 0\n"
                "Total Energy: 0\n"
                "\n"
                "Ticks elapsed: 0 of 100\n");
    }

    SECTION("ticks are shown alone when no maximum is configured") {
        AppConfig config = emptyEnvironmentConfig(0);
        Simulation simulation(&config, 0, "Test Simulation");
        simulation.run();

        REQUIRE(captureRunningStats(simulation) ==
                "Name: Test Simulation\n"
                "Size: 4x4\n"
                "Microorganisms: 0\n"
                "Dead Microorganisms: 0\n"
                "Total Energy: 0\n"
                "\n"
                "Ticks elapsed: 1\n");
    }

    SECTION("counts reflect a living population") {
        AppConfig config;
        config.setEnvironmentSize(3);
        config.setEntityFactor(1);
        config.setMaxTicks(100);
        Simulation simulation(&config, 0, "Test Simulation");

        // energies are drawn from rand(), so the expected total comes from the getter.
        std::ostringstream expected;
        expected << "Name: Test Simulation\n"
                 << "Size: 3x3\n"
                 << "Microorganisms: 3\n"
                 << "Dead Microorganisms: 0\n"
                 << "Total Energy: " << simulation.getEnergy() << "\n"
                 << "\n"
                 << "Ticks elapsed: 0 of 100\n";
        REQUIRE(captureRunningStats(simulation) == expected.str());
    }
}

TEST_CASE("Simulation finished stats report the grid's location count", "[simulation]") {
    AppConfig config = emptyEnvironmentConfig(100);
    Simulation simulation(&config, 0, "Test Simulation");
    simulation.run();

    std::ostringstream captured;
    std::streambuf* original = std::cout.rdbuf(captured.rdbuf());
    simulation.printFinishedStats();
    std::cout.rdbuf(original);

    REQUIRE(captured.str() ==
            "\n"
            "=== Simulation Complete ===\n"
            "Locations: 16\n"
            "Surviving Microorganisms: 0\n"
            "Dead Microorganisms: 0\n"
            "Total Energy: 0\n"
            "Ticks elapsed: 1\n");
}

// Logger Tests
// Each test logs to its own temporary file, so nothing here touches the log.*.txt files
// the simulation itself writes to the working directory.
namespace {

std::string makeTempLogPath() {
    char pattern[] = "/tmp/microbiome-logger-XXXXXX";
    int fd = mkstemp(pattern);
    close(fd);
    return pattern;
}

std::vector<std::string> readLines(const std::string& path) {
    std::ifstream in(path);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        lines.push_back(line);
    }
    return lines;
}

}

TEST_CASE("Logger writes each message on its own timestamped line", "[logger]") {
    std::string path = makeTempLogPath();
    {
        Logger logger(path);
        logger.log("first message");
        logger.log("second message");
    }

    std::vector<std::string> lines = readLines(path);
    REQUIRE(lines.size() == 2);
    for (const std::string& line : lines) {
        // "[<ctime() timestamp without its trailing newline>] <message>"; ctime() always
        // yields the fixed 24-character "Www Mmm dd hh:mm:ss yyyy" form.
        REQUIRE(line.front() == '[');
        REQUIRE(line.find("] ") == 25);
    }
    REQUIRE(lines[0].substr(lines[0].find("] ") + 2) == "first message");
    REQUIRE(lines[1].substr(lines[1].find("] ") + 2) == "second message");

    std::remove(path.c_str());
}

TEST_CASE("Logger truncates an existing log file when constructed", "[logger]") {
    std::string path = makeTempLogPath();
    {
        Logger logger(path);
        logger.log("from an earlier run");
    }
    {
        Logger logger(path);
        logger.log("from this run");
    }

    std::vector<std::string> lines = readLines(path);
    REQUIRE(lines.size() == 1);
    REQUIRE(lines[0].substr(lines[0].find("] ") + 2) == "from this run");

    std::remove(path.c_str());
}
