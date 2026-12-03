/****************************************************************************/
// C++ libsalt API implementation
/****************************************************************************/

#include <cstring>
#include <utils/config.h>
#include <utils/etc.h>
#include <boost/filesystem.hpp>

#include "LibsaltDefs.h"
#include "Simulation.h"
#include "VisClient.hpp"
#include <utils/PerformanceMetrics.h>

namespace libsalt {
    // ===========================================================================
    // static member initializations
    // ===========================================================================
    Clock::time_point Simulation::timeStart;
    Clock::time_point Simulation::timeEnd;
    std::string Simulation::scenarioFile;
    std::string Simulation::partitionID;
    std::string Simulation::outdirPrefix;

    SALT::SimulationController* Simulation::SC = nullptr;
    SALT::Router * Simulation::RT = nullptr;
    VisClient* VC = nullptr;

    // ===========================================================================
    // static member definitions
    // ===========================================================================

    void Simulation::_load_with_outdir_prefix(int options) {
        // Create simulation controller
        SC = new SALT::SimulationController();
        SALT::Result configResult = SC->configureSimulationWithOutDirPrefix(scenarioFile,outdirPrefix, options);
        if (configResult == SALT::FAILURE) {
            std::cerr << "--- Error: Configuration Failed ---" << std::endl;
            return;
        }
        cout << "--- Configuration Done ---" << endl;

        SC->printSimulationSetting();

        // #define RENDER
        #ifdef RENDER
        render()
        #endif

        // ===========================================
        // Start TCP server
        // master's host and port
        string host = SC->getScenarioInfo()->simhost;
        int port = SC->getScenarioInfo()->simport;
        int interval = SC->getScenarioInfo()->siminterval;
        if (port != 0) {
            VC = new VisClient(SC, host, port);
            VC->interval = interval;
            VC->start();
        }
        // ===========================================

        // Run simulation
        timeStart = Clock::now();
        std::cout << "[Simulation Start]" << std::endl;
        SC->assertReady();
    }

    void Simulation::_load_with_event_option(int options, int with_router) {
        // Create simulation controller
        SC = new SALT::SimulationController();

        SALT::Result configResult = SC->configureSimulation(scenarioFile, "", options);
        if (configResult == SALT::FAILURE) {
            std::cerr << "--- Error: Configuration Failed ---" << std::endl;
            return;
        }
        cout << "--- Configuration Done ---" << endl;

        if (with_router == 1) {
            setConfigForRouting();
        }

        SC->printSimulationSetting();

        // #define RENDER
        #ifdef RENDER
        render()
        #endif

        // ===========================================
        // Start TCP server
        // master's host and port
        string host = SC->getScenarioInfo()->simhost;
        int port = SC->getScenarioInfo()->simport;
        int interval = SC->getScenarioInfo()->siminterval;
        if (port != 0) {
            VC = new VisClient(SC, host, port);
            VC->interval = interval;
            VC->start();
        }
        // ===========================================

        // Run simulation
        timeStart = Clock::now();
        std::cout << "[Simulation Start]" << std::endl;
        SC->assertReady();
    }

    void Simulation::_load(int with_router) {
        // Create simulation controller
        SC = new SALT::SimulationController();

        SALT::Result configResult = SC->configureSimulation(scenarioFile);
        if (configResult == SALT::FAILURE) {
            std::cerr << "--- Error: Configuration Failed ---" << std::endl;
            return;
        }

        cout << "--- Configuration Done ---" << endl;

        if (with_router == 1) {
            setConfigForRouting();
        }

        SC->printSimulationSetting();

        // #define RENDER
        #ifdef RENDER
        render()
        #endif

        // ===========================================
        // Start TCP server
        // master's host and port
        string host = SC->getScenarioInfo()->simhost;
        int port = SC->getScenarioInfo()->simport;
        int interval = SC->getScenarioInfo()->siminterval;
        if (port != 0) {
            VC = new VisClient(SC, host, port);
            VC->interval = interval;
            VC->start();
        }
        // ===========================================

        // if (with_router == 1) --> Run simulation with router
        if (with_router == 1) {
            SALT::performance::Scope timer(SALT::performance::ROUTER_PREPROCESS);
            RT->runData(SC);
        }

        // Run simulation
        timeStart = Clock::now();
        std::cout << "[Simulation Start]" << std::endl;
        SC->assertReady();
    }

    void Simulation::load(std::string argv, std::string outdir_prefix, int options, int with_router) {
        if (argv == "") {
            std::cerr << "--- Error: Scenario File Not Specified ---" << std::endl;
            return;
        }
        // Simulation owns SC and RT; require close before a new session.
        if (SC != nullptr || RT != nullptr) {
            throw std::runtime_error("Simulation already loaded; close before loading again.");
        }
        SALT::performance::metrics().beginSession();
        if (outdir_prefix == "") {
            scenarioFile = argv;
            std::cout << "scenarioFile: " << scenarioFile << std::endl;
            std::cout << "event_option: " << options << std::endl;
            std::cout << "with_router: " << with_router << std::endl;
            if (options == 0) {
                _load(with_router);
            } else {
                _load_with_event_option(options, with_router);
            }
        } else {
            // ToDo: in case of (outdirPrefix + eventOption (+ with_router))
            scenarioFile = argv;
            outdirPrefix = outdir_prefix;
            std::cout << "scenarioFile: " << scenarioFile << std::endl;
            std::cout << "Customized SimName: " << outdirPrefix << std::endl;
            std::cout << "event_option: " << options << std::endl;
            std::cout << "with_router: " << with_router << std::endl;
            _load_with_outdir_prefix(options);
        }
        SALT::performance::metrics().endInitialization();
        if (SALT::performance::metrics().enabled && SC != nullptr &&
                SC->myVehicleManager != nullptr) {
            SALT::performance::metrics().restrictedRollbackStart =
                SC->myVehicleManager->getRestrictedEntryRollbackCount();
        }
    }

    void
    Simulation::render() {
        // Road Network Rendering
        auto nodes = SC->getNodeList();
        for (auto node: nodes) {
            std::cout << "Node " << node->getID() << " shape: " << node->getShape() << std::endl;
        }

        auto links = SC->getLinkList();
        for (auto link: links){
            std::cout << "Link " << link->getID() << " #section: " << link->getNumSection() << " #lane: " << link->getNumLane() << " shape: " << link->getShape() << std::endl;
        }

        auto cells = SC->getCellList();
        for(auto cell: cells){
            std::cout << "Cell " << cell->getMyLink()->getID() << "-" << cell->getSection() << "-" << cell->getLane() << ": " << cell->getMyCurrentVolume() << std::endl;
        }

        // Traffic Signal Rendering
        auto trafficSignals = SC->getTrafficSignalList();
        for (auto ts : trafficSignals){
            SALT::Node* signalizedNode = ts->getMyNode();
            string currentSignalState = signalizedNode->getCurrentTrafficSignalState(); //
            // iterate over all the connections on the node
            cout << signalizedNode->getID() << endl;
            auto conns = signalizedNode->getOrderedConnectionList();
            for (unsigned order = 0; order < conns.size(); order++){
                SALT::Connection* targetConnection = conns[order];
                // get connection's info and traffic signal on the connection
                SALT::Link* fromLink = targetConnection->getFromLink(); // where to render
                int fromLane = targetConnection->getFromLane(); // where to render
                SALT::Vector2D direction = targetConnection->getDirection(); // what to render (vector img)
                std::string rotationDir = targetConnection->getRotationDir(); // "L", "S", "R"
                char& currentSignal = currentSignalState[order]; // one of 'G', 'g', 'r','y'

                // render a colored(signal) arrow(direction vector) at location(fromLink,fromLane)
             std::cout << "Render a colored(" << string(1, currentSignal) << ") turn info(" << rotationDir << ")\t at (" << fromLane << ")th lane of Link" << fromLink->getID() << std::endl;
            }
            std::cout << "Done\n";;
        }
    }

    bool
    Simulation::isLoaded() {
        if (SC->getSimulationState() != SALT::SIMULATION_READY) {
            return false;
        }
        return true;
    }

    void
    Simulation::step(const int timestep) {
        SALT::SALTTime endStep = (SALT::SALTTime)timestep;
        SALT::SALTTime currentStep = SC->getCurrentStep();

        // cout << "SC->getBeginStep(): " << SC->getBeginStep() << ", SC->getEndStep(): " << SC->getEndStep() << ", currentStep: " << currentStep << endl;
        if (SC->getEndStep() < currentStep) {
            return;
        }

        SALT::performance::metrics().beginLoop(false);
        do {
            auto timeStepStart = Clock::now();
            currentStep = SC->getCurrentStep();
#ifdef DEBUG
            std::cout << "(Step " << currentStep << ")" << std::endl;
#endif

            // update status of vehicles, traffic signals and events
            SC->doSimulationStep(currentStep);

// #define RENDER
#ifdef RENDER
            // access only the activated cells at the current step
            const auto activeCells = SC->getActiveCellSet();
            for (auto activeCell: activeCells){
                string cellID= activeCell->getID();
                int currentVehNum = activeCell->getMyCurrentVolume();
                float density = (5.0f * currentVehNum) / activeCell->getMyLength();
                std::cout << "Cell id: " << cellID << " current #(veh): " << currentVehNum << " density: " << density << std::endl;
            }
#endif

            SC->printStep(currentStep, 20);

            auto timeStepEnd = Clock::now();
            auto elapsedTime = chrono::duration_cast<std::chrono::milliseconds>(timeStepEnd - timeStepStart).count();
            {
                SALT::performance::Scope timer(SALT::performance::PROGRESS);
                SC->writeProgress(currentStep, std::to_string(elapsedTime));
            }

            // Send visualization data to VisServer
            if (VC != nullptr) {
                VC->updateProgress(SC->getProgress());
                int interval = VC->interval; // Visualization only; movement is unchanged.
                if (interval > 0 && currentStep % interval == 0) {
                    try { VC->sendDataMessageInternal(); }
                    catch (const std::exception& e) {
                        std::cerr << "[VisClient] DATA construction failed: " << e.what() << std::endl;
                        VC->stop();
                    }
                }
            }

            if (endStep > currentStep) {
                SC->increaseCurrentStep();
            }
        } while (endStep > currentStep);

    }

    void
    Simulation::setCurrentStep(const int timestep) {
        SALT::SALTTime endStep = (SALT::SALTTime)timestep;
        SALT::SALTTime currentStep = SC->getCurrentStep();

        std::cout << "[Jump currentStep from " << currentStep << " to " << endStep << "]" << std::endl;

        do {
            // std::cout << "(Step " << currentStep << ")" << std::endl;
            if (endStep > currentStep) {
                SC->increaseCurrentStep();
            }
            currentStep = SC->getCurrentStep();
        } while (endStep > currentStep);

    }

    void
    Simulation::close(const std::string& reason) {
        // Validate output before destroying Router or any owning Core object.
        if (SC != nullptr && SC->myVehicleManager != nullptr
                && SC->myVehicleManager->flushPendingTrajectory() != SALT::SUCCESS)
            throw std::runtime_error("close refused: trajectory records are not serialized");
        auto& perf = SALT::performance::metrics();
        perf.endLoop();
        // Read before destruction; no container copies or full vehicle scans.
        if (perf.enabled && SC != nullptr) {
            if (SC->myNetworkManager != nullptr) {
                perf.validCells = SC->myNetworkManager->getValidCellList().size();
                perf.activeCells = SC->myNetworkManager->getMyActiveCellSet().size();
            }
            if (SC->myVehicleManager != nullptr) {
                auto* vm = SC->myVehicleManager;
                perf.standby = vm->getStandbyVehicleCount();
                perf.runningSet = vm->getRunningSetVehicleCount();
                perf.virtualTransit = vm->getVirtualTransitVehicleCount();
                perf.restrictedRollbackFinal = vm->getRestrictedEntryRollbackCount();
                perf.restrictedRollbackSnapshotAvailable = true;
                perf.arrived = vm->getTerminationCount(SALT::VehicleTerminationReason::ARRIVED);
                const SALT::VehicleTerminationReason reasons[] = {
                    SALT::VehicleTerminationReason::NO_VALID_ROUTE,
                    SALT::VehicleTerminationReason::REROUTE_TIMEOUT,
                    SALT::VehicleTerminationReason::TELEPORT_FAILED,
                    SALT::VehicleTerminationReason::RECOVERY_LIMIT_EXCEEDED,
                    SALT::VehicleTerminationReason::INVALID_ROUTE
                };
                for (auto termination : reasons) perf.terminated += vm->getTerminationCount(termination);
                perf.snapshotAvailable = true;
            }
        }
        SALT::performance::Metrics::Clock::time_point cleanupStart;
        if (perf.enabled) cleanupStart = SALT::performance::Metrics::Clock::now();
        timeEnd = Clock::now();
        std::cout << "[Simulation End]" << std::endl;
        auto elapsedTime = chrono::duration_cast<std::chrono::seconds>(timeEnd - timeStart).count();
        std::cout << "Elapsed Time: " << elapsedTime << " seconds" << std::endl;

        // RT borrows Network Link pointers; destroy it while SC is still alive.
        // Python/SWIG getRouter() returns a borrowed pointer, not an owner.
        delete RT;
        RT = nullptr;

        // VisClient borrows SC and network objects: drain/join callbacks first.
        if (VC != nullptr) {
            if (SC != nullptr) VC->updateProgress(SC->getProgress());
            VC->stop();
            delete VC;
            VC = nullptr;
        }

//        SC->stop();
        delete SC;
        SC = nullptr;
        if (perf.enabled) {
            const double cleanup = SALT::performance::Metrics::elapsed(
                cleanupStart, SALT::performance::Metrics::Clock::now());
            perf.finish(cleanup);
        }
    }

    void Simulation::beginPerformanceLoop() {
        SALT::performance::metrics().beginLoop(true);
    }

    void Simulation::endPerformanceLoop() {
        SALT::performance::metrics().endLoop();
    }

    int
    Simulation::getCurrentStep() {
        return SC->getCurrentStep();
    }

    int
    Simulation::getBeginStep() {
        return SC->getBeginStep();
    }

    int
    Simulation::getEndStep() {
        return SC->getEndStep();
    }

    SALT::NetworkManager*
    Simulation::getNetworkManager() {
        return SC->myNetworkManager;
    }

    SALT::VehicleManager*
    Simulation::getVehicleManager() {
        return SC->myVehicleManager;
    }

    SALT::TrafficSignalManager*
    Simulation::getTrafficSignalManager() {
        return SC->myTrafficSignalManager;
    }

    void Simulation::printVehicleStatus() {
        SC->myVehicleManager->print();
        //SC->myVehicleManager->printStatus(SALT::MICRO);
    }

    SALT::SimulationController *Simulation::getSimulationController() {
        return SC;
    }

    bool Simulation::setConfigForRouting() {
        SALT::performance::Scope timer(SALT::performance::ROUTER_CONFIG);
        cout<<"--- Set Configuration for Router ---"<<endl;
        cout<<"--- Scenario File: "<<scenarioFile<<endl;
        if (RT != nullptr) {
            throw std::runtime_error("Router already configured; close before reconfiguring.");
        }
        RT = new SALT::Router();
        string global_path = "";
        vector<std::string> row = RT->split(scenarioFile, ' ');
        for (int i = 0; i < row.size(); i++)
        {
            if (row[i].size() != 0)
            {
                vector<std::string> row2 = RT->split(row[i], '/');
                for (int j = 0; j < row2.size() - 1; j++)
                {
                    global_path = global_path + row2[j] + "/";
                }
            }
        }
        cout << "-----> 전역 파일 경로 : " << global_path << endl;
        RT->set_global_path(global_path);
        auto ret = RT->getConfig(scenarioFile);
        if (ret) {
            cout << " ret = " << ret << endl;
            int num_vertices = (int)SC->getLinkList().size();
            RT->set_num_vertices(num_vertices);
            cout << "--- Router Configuration Done ---" << endl;
        } else {
            cout << "--- Error: Fail to Configuration for Router ---" << endl;
            exit(1);
        }
        return ret;
    }

    SALT::Router *Simulation::getRouter() {
        return RT;
    }

    SALT::EventManager * Simulation::getEventManager() {
        return SC->myEventManager;
    }
} // end of namespace libsalt

/****************************************************************************/