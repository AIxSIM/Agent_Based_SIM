#include <iostream>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <cmath>
#include <iomanip>
#include <set>
#include <thread>
#include <unordered_map>
#include <boost/bind.hpp>
#include <boost/smart_ptr.hpp>
#include <boost/asio.hpp>
#include <boost/thread/scoped_thread.hpp>
#include <boost/tokenizer.hpp>
#include <boost/lexical_cast.hpp>
#include <boost/algorithm/string.hpp>
#include <utils/etc.h>
#include "VisClient.hpp"
#include "Link.h"
#include "Cell.h"
#include "Vehicle.h"
#include "Simulation.h"
#include "VisMsg.h"

using boost::asio::ip::tcp;

namespace libsalt {

    /**
     * Constructor.
     */
    VisClient::VisClient(SALT::SimulationController* SC_, std::string& remoteHost_, int remotePort_) : SC(SC_), remoteHost(remoteHost_), remotePort(remotePort_), strand(io), socket(io), shutdownTimer(io) {
        if (SC != nullptr) {
            simulationId = SC->getSimID();
            updateProgress(SC->getProgress());
        }
        std::cout << std::fixed << std::setprecision(6)
                  << "[DefaultView] roadType=cell, extend="
                  << minx << "," << miny << " " << maxx << "," << maxy
                  << std::endl;

        statusTimer.reset(new boost::asio::deadline_timer(io, boost::posix_time::seconds(statusSleepTime)));
        statusTimer->async_wait(strand.wrap(boost::bind(&VisClient::sendStatusMessage, this, boost::asio::placeholders::error)));

        // Disabled for step-based data sending
        // dataTimer = new boost::asio::deadline_timer(io, boost::posix_time::seconds(dataSleepTime));
        // dataTimer->async_wait(strand.wrap(boost::bind(&VisClient::sendDataMessage, this, boost::asio::placeholders::error)));
    }

    /**
     * Handle connection operation.
     */
    void VisClient::handleConnection(const boost::system::error_code &e) {
        if (e) {
            // an error occurred
            requestShutdown(true, "connection failed");
            return;
        }
        {
            std::lock_guard<std::mutex> submit(submissionMutex);
            if (shutdownRequested.load()) return;
            accepting.store(true);
        }

        // Successfully established connection
        std::cout << __FUNCTION__ << "() Connected to VisServer: " << remoteHost << ":" << std::to_string(remotePort) << std::endl;

        // Send init message
        sendInitMessage();

        // Read 1st message
        read();
    }

    /**
     * Asynchronously read a data structure from the socket
     */
    void VisClient::read() {
        if (shutdownRequested.load()) return;
        std::memset(data, 0, sizeof(data));
        boost::asio::async_read(socket, boost::asio::buffer(data, sizeof(MsgHeader)),
            strand.wrap(boost::bind(&VisClient::handleRead, this,
                boost::asio::placeholders::error, boost::asio::placeholders::bytes_transferred)));
    }

    /**
     * Handle completion of read message
     */
    void VisClient::handleRead(const boost::system::error_code& e, const size_t bytes_transferred) {
        if (shutdownRequested.load()) return;
        if (e) {
            requestShutdown(e != boost::asio::error::eof, "header read failed or peer EOF");
            return;
        }
        if (bytes_transferred != sizeof(MsgHeader)) {
            requestShutdown(true, "short message header");
            return;
        }
        MsgHeader header;
        std::memcpy(&header, data, sizeof(header));
        if (header.type == MSG_STOP && header.bodySize == 0) {
            requestShutdown(false, "peer STOP");
            return; // STOP closes visualization; it does not stop core movement.
        }
        if (header.type != MSG_SET || header.bodySize != sizeof(float) * EXTEND_LENGTH + sizeof(VisRoadType)) {
            requestShutdown(true, "unsupported type or invalid SET body length");
            return;
        }
        const std::size_t size = header.bodySize;
        boost::asio::async_read(socket, boost::asio::buffer(data, size),
            strand.wrap([this, size, header](const boost::system::error_code& error, std::size_t received) {
                if (shutdownRequested.load()) return;
                if (error || received != size) {
                    requestShutdown(true, "SET body read failed");
                    return;
                }
                float extent[EXTEND_LENGTH];
                VisRoadType type;
                std::memcpy(extent, data, sizeof(extent));
                std::memcpy(&type, data + sizeof(extent), sizeof(type));
                if ((type != LINK && type != CELL) ||
                    !std::isfinite(extent[0]) || !std::isfinite(extent[1]) ||
                    !std::isfinite(extent[2]) || !std::isfinite(extent[3])) {
                    requestShutdown(true, "invalid viewport");
                    return;
                }
                {
                    std::lock_guard<std::mutex> lock(viewStateMutex);
                    roadType = type;
                    minx = extent[0]; miny = extent[1];
                    maxx = extent[2]; maxy = extent[3];
                    viewRevision.fetch_add(1);
                }
                std::cout << "[SetMsg] timestamp=" << header.timestamp
                          << ", bodySize=" << header.bodySize
                          << ", roadType=" << static_cast<unsigned int>(type)
                          << ", extend=" << extent[0] << "," << extent[1]
                          << " " << extent[2] << "," << extent[3] << std::endl;
                read();
            }));
    }

    /**
     * Send init message to VisServer.
     */
    void VisClient::sendInitMessage() {
        // std::cout << __FUNCTION__ << "() Starting " << std::endl;

        if (accepting.load() && status.load() == VisClientState::RUNNING) {
            InitMsg msg = InitMsg();
            msg.header = MsgHeader();
            msg.header.type = MSG_INIT;

            const auto p1 = std::chrono::system_clock::now();
            long timestamp = std::chrono::duration_cast<std::chrono::seconds>(
                    p1.time_since_epoch()).count();
            msg.header.timestamp = timestamp;

            std::memset(msg.simulationId, 0, sizeof(msg.simulationId));
            //std::strncpy(msg.simulationId, simulationId.c_str(), sizeof(msg.simulationId) - 1);
            std::strncpy(msg.simulationId, simulationId.c_str(), MAX_SIMULATION_ID);
            msg.header.bodySize = sizeof(msg.simulationId);

            // std::cout << "[InitMsg] timestamp=" << msg.header.timestamp << ", simulationId=[" << msg.simulationId << "]" << std::endl;
            std::cout << std::fixed << std::setprecision(0)
                      << "[InitMsg] timestamp=" << msg.header.timestamp
                      << ", simulationId=[" << std::string(msg.simulationId, sizeof(msg.simulationId)) << "]" << std::endl;

            enqueueWrite(&msg, sizeof(MsgHeader) + msg.header.bodySize);
        }
    }

    /**
     * Tokenize shape string to vector of string.
     */
    vector<string>
    VisClient::tokenizeShape(const std::string& data, const std::string& dropped_delim, const std::string& kept_delim) {
        // boost::char_separator<char> sep(dropped_delim.c_str(), kept_delim.c_str(), boost::keep_empty_tokens);
        boost::char_separator<char> sep(dropped_delim.c_str(), kept_delim.c_str(), boost::drop_empty_tokens);
        boost::tokenizer<boost::char_separator<char>> tokens(data, sep);

        vector<std::string> result { begin(tokens), end(tokens) };
        return result;
    }

    /**
     * Rebuild the visible-road cache for the latest SET viewport.
     *
     * This method is intentionally called from the DataMsg/simulation thread,
     * not from the asynchronous SET handler. Geometry is parsed once per SET
     * revision and is not reparsed for every DataMsg.
     */
    void VisClient::rebuildVisibleRoadCache(VisRoadType currentRoadType,
                                            float currentMinx,
                                            float currentMiny,
                                            float currentMaxx,
                                            float currentMaxy,
                                            unsigned long long currentViewRevision) {
        const auto cacheStart = std::chrono::steady_clock::now();

        visibleLinks.clear();
        visibleCells.clear();

        if (currentRoadType == VisRoadType::LINK) {
            const std::vector<SALT::Link*> links = SC->getLinkList();
            visibleLinks.reserve(links.size());

            for (SALT::Link* link : links) {
                std::vector<std::string> shapes;
                boost::split(shapes, link->getShape(), boost::is_any_of(" ,"));
                if (shapes.size() < 4) {
                    continue;
                }

                const float roadMinx = boost::lexical_cast<float>(shapes[0]);
                const float roadMiny = boost::lexical_cast<float>(shapes[1]);
                const float roadMaxx = boost::lexical_cast<float>(shapes[shapes.size() - 2]);
                const float roadMaxy = boost::lexical_cast<float>(shapes[shapes.size() - 1]);

                if ((roadMinx >= currentMinx) && (roadMiny <= currentMiny) &&
                    (roadMaxx <= currentMaxx) && (roadMaxy > currentMaxy)) {
                    visibleLinks.push_back(link);
                }
            }
        } else {
            const std::vector<SALT::CellInterface*> cells = SC->getCellList();
            visibleCells.reserve(cells.size());

            for (SALT::CellInterface* cell : cells) {
                std::vector<std::string> shapes;
                boost::split(shapes, cell->getMyLink()->getShape(), boost::is_any_of(" ,"));
                if (shapes.size() < 4) {
                    continue;
                }

                const float roadMinx = boost::lexical_cast<float>(shapes[0]);
                const float roadMiny = boost::lexical_cast<float>(shapes[1]);
                const float roadMaxx = boost::lexical_cast<float>(shapes[shapes.size() - 2]);
                const float roadMaxy = boost::lexical_cast<float>(shapes[shapes.size() - 1]);

                if ((roadMinx >= currentMinx) && (roadMiny <= currentMiny) &&
                    (roadMaxx <= currentMaxx) && (roadMaxy >= currentMaxy)) {
                    visibleCells.push_back(cell);
                }
            }
        }

        cachedViewRevision = currentViewRevision;

        const std::chrono::duration<double> cacheElapsed =
                std::chrono::steady_clock::now() - cacheStart;
        std::cout << "[ViewCache] revision=" << cachedViewRevision
                  << ", roadType=" << currentRoadType
                  << ", visibleLinks=" << visibleLinks.size()
                  << ", visibleCells=" << visibleCells.size()
                  << ", rebuildTime=" << std::fixed << std::setprecision(6)
                  << cacheElapsed.count() << " sec" << std::endl;
    }

    /**
     * Send periodic data message to VisServer
     */
    void VisClient::sendDataMessage(const boost::system::error_code& e) {
        if (!e && !shutdownRequested.load()) {
            requestShutdown(true, "timer DATA construction is unsupported; use step-owned DATA");
        }
    }

    void VisClient::sendDataMessageInternal() {
        bool expected = false;
        if (!dataMessageRunning.compare_exchange_strong(expected, true)) {
            std::cerr << "[DataMsg] skipped: previous construction is still running" << std::endl;
            return;
        }

        struct RunningGuard {
            std::atomic<bool>& flag;
            ~RunningGuard() { flag.store(false); }
        } runningGuard { dataMessageRunning };

        std::lock_guard<std::mutex> buildLock(dataBuildMutex);
        if (!accepting.load() || shutdownRequested.load()) return;
        const auto perfStart = std::chrono::steady_clock::now();

        if (accepting.load() && status.load() == VisClientState::RUNNING) {

            VisRoadType currentRoadType;
            float currentMinx;
            float currentMiny;
            float currentMaxx;
            float currentMaxy;
            unsigned long long currentViewRevision;
            {
                std::lock_guard<std::mutex> lock(viewStateMutex);
                currentRoadType = roadType;
                currentMinx = minx;
                currentMiny = miny;
                currentMaxx = maxx;
                currentMaxy = maxy;
                currentViewRevision = viewRevision.load();
            }

            if (cachedViewRevision != currentViewRevision) {
                rebuildVisibleRoadCache(currentRoadType,
                                        currentMinx,
                                        currentMiny,
                                        currentMaxx,
                                        currentMaxy,
                                        currentViewRevision);
            }

            unsigned int msgSize = 0;

            DataMsg msg = DataMsg();
            msg.header = MsgHeader();
            msg.header.type = MSG_DATA;

            const auto p1 = std::chrono::system_clock::now();
            long timestamp = std::chrono::duration_cast<std::chrono::seconds>(
                    p1.time_since_epoch()).count();
            msg.header.timestamp = timestamp;

            msgSize += sizeof(MsgHeader);

            int numRoads = 0;
            unsigned int truncatedClassRoads = 0;
            unsigned int maxVehiclesOnRoad = 0;
            std::string maxVehiclesRoadId;
            double getVehiclesSeconds = 0.0;
            double averageSpeedSeconds = 0.0;
            unsigned int missingVehicleIndexCount = 0;

            // Build a fresh index for this DataMsg. The simulation step is
            // blocked while this function runs, so these pointers remain
            // valid for the lifetime of the local index. Rebuilding on every
            // DataMsg automatically includes newly departed vehicles and
            // excludes vehicles no longer in the running set.
            const auto vehicleIndexStart = std::chrono::steady_clock::now();
            if (SC == nullptr || SC->myVehicleManager == nullptr) {
                requestShutdown(true, "no vehicle manager for visualization frame");
                return;
            }
            const std::set<SALT::VehicleInterface*> runningVehicles =
                    SC->myVehicleManager->getRunningSet();
            std::unordered_map<std::string, SALT::VehicleInterface*> runningVehicleIndex;
            runningVehicleIndex.reserve(runningVehicles.size());
            for (SALT::VehicleInterface* vehicle : runningVehicles) {
                if (vehicle != nullptr) {
                    runningVehicleIndex.emplace(vehicle->getMyName(), vehicle);
                }
            }
            const double vehicleIndexSeconds = std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - vehicleIndexStart).count();

            if (currentRoadType == VisRoadType::LINK) {
                for (SALT::Link* link : visibleLinks) {
                    const auto vehiclesStart = std::chrono::steady_clock::now();
                    std::vector<std::string> vehicles = link->getVehicles();
                    getVehiclesSeconds += std::chrono::duration<double>(
                            std::chrono::steady_clock::now() - vehiclesStart).count();
                    int numVehicles = vehicles.size();
                    if (numVehicles == 0) {
                        continue;
                    }
                    if (numRoads >= MAX_ROADS) {
                        std::cerr << "[DataMsg] road list truncated at " << MAX_ROADS << std::endl;
                        break;
                    }
                        Road& road = msg.roads[numRoads];
                        road = Road();

                        std::memset(road.roadId, 0, sizeof(road.roadId));
                        std::strncpy(road.roadId, link->getID().c_str(), sizeof(road.roadId) - 1);
                        msgSize += sizeof(road.roadId);
                        //std::cout << "roadId=" << road.roadId << ", size=" << sizeof(road.roadId) << std::endl;

                        // =========================
                        // Get link's traffic signal
                        // =========================
                        std::vector<SALT::Link*> nextLinks = link->getNextLinks();
                        road.currentSignal = VisSignalType::RED;
                        for (auto nextLink : nextLinks) {
                            // rotationDir: s(straight), l(left), r(right)
                            std::string rotationDir = link->computeConnectionRotation(*nextLink);
                            // cout << "rotationDir=" << rotationDir << endl;

                            // Do not consider right direction
                            if (rotationDir != "r") {
                                SALT::TrafficSignalState state = link->getTrafficSignalState(nextLink);
                                // if one of the signals is GREEN, link's signal is GREEN
                                if (state == SALT::TrafficSignalState::GREEN) {
                                    road.currentSignal = VisSignalType::GREEN;
                                    break;
                                }
                            }
                        }

                        msgSize += sizeof(road.currentSignal);

                        const int encodedNumVehicles = std::min(numVehicles, static_cast<int>(MAX_VEHICLES));
                        // Keep the actual number of vehicles on the road. Only
                        // the per-vehicle class samples stored in vehicles[]
                        // are capped by the fixed wire-format capacity.
                        road.numVehicles = static_cast<unsigned int>(numVehicles);
                        if (numVehicles > static_cast<int>(MAX_VEHICLES)) {
                            ++truncatedClassRoads;
                            if (static_cast<unsigned int>(numVehicles) > maxVehiclesOnRoad) {
                                maxVehiclesOnRoad = static_cast<unsigned int>(numVehicles);
                                maxVehiclesRoadId = link->getID();
                            }
                        }

                        msgSize += sizeof(road.numVehicles);

                        // ===================================================
                        // Calculate size of vehicles
                        // ---------------------------------------------------
                        // 1. variable size
                        //road.vehicles = static_cast<VisVehicleClass *>(malloc(road.numVehicles * sizeof(VisVehicleClass)));
                        //msgSize += road.numVehicles * sizeof(VisVehicleClass);
                        //roadsSize += road.numVehicles * sizeof(VisVehicleClass);
                        // 2. fixed size
                        msgSize += sizeof(road.vehicles);
                        // ===================================================

                        //cout << "numVehicles=" << numVehicles << ", vehicles.size()=" << vehicles.size() << endl;
                        for (int i = 0; i < encodedNumVehicles; i++) {
                            const std::string& vehicleID = vehicles[i];
                            const auto vehicleIt = runningVehicleIndex.find(vehicleID);
                            if (vehicleIt != runningVehicleIndex.end() &&
                                vehicleIt->second != nullptr &&
                                vehicleIt->second->getMyClass() == SALT::BUS) {
                                road.vehicles[i] = VisVehicleClass::LARGE;
                            } else {
                                road.vehicles[i] = VisVehicleClass::SMALL;
                                if (vehicleIt == runningVehicleIndex.end()) {
                                    ++missingVehicleIndexCount;
                                }
                            }
                        }

                        const auto speedStart = std::chrono::steady_clock::now();
                        road.speed = (unsigned int)Link::getAverageVehicleSpeed(road.roadId);
                        averageSpeedSeconds += std::chrono::duration<double>(
                                std::chrono::steady_clock::now() - speedStart).count();
                        msgSize += sizeof(road.speed);
                        // std::cout << "roadId=" << road.roadId << ", currentSignal=" << road.currentSignal << ", numVehicles=" << road.numVehicles << ", speed=" << road.speed << std::endl;

                        ++numRoads;

                        // TEST: only 3 roads
//                            if (numRoads == 3) {
//                                break;
//                            }
                }
            } else {
                // roadType == CELL
                for (SALT::CellInterface* cell : visibleCells) {
                    const auto vehiclesStart = std::chrono::steady_clock::now();
                    std::vector<std::string> vehicles = cell->getVehicles();
                    getVehiclesSeconds += std::chrono::duration<double>(
                            std::chrono::steady_clock::now() - vehiclesStart).count();
                    int numVehicles = vehicles.size();
                    if (numVehicles == 0) {
                        continue;
                    }
                    if (numRoads >= MAX_ROADS) {
                        std::cerr << "[DataMsg] road list truncated at " << MAX_ROADS << std::endl;
                        break;
                    }
                        Road& road = msg.roads[numRoads];
                        road = Road();

                        std::memset(road.roadId, 0, sizeof(road.roadId));
                        std::strncpy(road.roadId, cell->getID().c_str(), sizeof(road.roadId) - 1);
                        msgSize += sizeof(road.roadId);

                        road.currentSignal = VisSignalType::GREEN;

                        // =========================
                        // Get cell's traffic signal
                        // =========================
                        SALT::Link* link = cell->getMyLink();
                        std::vector<SALT::Link*> nextLinks = link->getNextLinks();
                        // Default is RED
                        road.currentSignal = VisSignalType::RED;
                        for (auto nextLink : nextLinks) {
                            SALT::Connection* conn = link->getConnectionTo(nextLink, cell->getLane());
                            if (conn != nullptr) {
                                SALT::TrafficSignalState state = link->getTrafficSignalState(nextLink);
                                // if one of the signals is GREEN, link's signal is GREEN
                                if (state == SALT::TrafficSignalState::GREEN) {
                                    road.currentSignal = VisSignalType::GREEN;
                                    break;
                                }
                            }
                        }

                        msgSize += sizeof(road.currentSignal);

                        const int encodedNumVehicles = std::min(numVehicles, static_cast<int>(MAX_VEHICLES));
                        // Keep the actual number of vehicles on the road. Only
                        // the per-vehicle class samples stored in vehicles[]
                        // are capped by the fixed wire-format capacity.
                        road.numVehicles = static_cast<unsigned int>(numVehicles);
                        if (numVehicles > static_cast<int>(MAX_VEHICLES)) {
                            ++truncatedClassRoads;
                            if (static_cast<unsigned int>(numVehicles) > maxVehiclesOnRoad) {
                                maxVehiclesOnRoad = static_cast<unsigned int>(numVehicles);
                                maxVehiclesRoadId = cell->getID();
                            }
                        }

                        msgSize += sizeof(road.numVehicles);

                        // ===================================================
                        // Calculate size of vehicles
                        // ---------------------------------------------------
                        // 1. variable size
                        // road.vehicles = static_cast<VisVehicleClass *>(malloc(road.numVehicles * sizeof(VisVehicleClass)));
                        // msgSize += road.numVehicles * sizeof(VisVehicleClass);
                        // 2. fixed size
                        msgSize += sizeof(road.vehicles);
                        // ===================================================

                        for (int i = 0; i < encodedNumVehicles; i++) {
                            const std::string& vehicleID = vehicles[i];
                            const auto vehicleIt = runningVehicleIndex.find(vehicleID);
                            if (vehicleIt != runningVehicleIndex.end() &&
                                vehicleIt->second != nullptr &&
                                vehicleIt->second->getMyClass() == SALT::BUS) {
                                road.vehicles[i] = VisVehicleClass::LARGE;
                            } else {
                                road.vehicles[i] = VisVehicleClass::SMALL;
                                if (vehicleIt == runningVehicleIndex.end()) {
                                    ++missingVehicleIndexCount;
                                }
                            }
                        }

                        const auto speedStart = std::chrono::steady_clock::now();
                        double speedSum = 0.0;
                        unsigned int speedVehicleCount = 0;
                        for (const std::string& vehicleID : vehicles) {
                            const auto vehicleIt = runningVehicleIndex.find(vehicleID);
                            if (vehicleIt == runningVehicleIndex.end() || vehicleIt->second == nullptr) {
                                continue;
                            }
                            speedSum += vehicleIt->second->getMySpeed();
                            ++speedVehicleCount;
                        }
                        road.speed = speedVehicleCount > 0
                                ? static_cast<unsigned int>(speedSum / speedVehicleCount)
                                : 0;
                        averageSpeedSeconds += std::chrono::duration<double>(
                                std::chrono::steady_clock::now() - speedStart).count();
                        msgSize += sizeof(road.speed);
                        // std::cout << "roadId=" << road.roadId << ", currentSignal=" << road.currentSignal << ", numVehicles=" << road.numVehicles << ", speed=" << road.speed << std::endl;

                        ++numRoads;
                }
            }

            if (numRoads > 0) {
                msg.numRoads = numRoads;
                // Use the packed wire-layout size directly. This avoids any
                // drift between manual field accounting and the actual packet.
                msgSize = static_cast<unsigned int>(
                        sizeof(MsgHeader) + sizeof(msg.numRoads) +
                        static_cast<std::size_t>(numRoads) * sizeof(Road));

                msg.header.bodySize = msgSize - sizeof(MsgHeader);

                const auto perfEnd = std::chrono::steady_clock::now();
                const std::chrono::duration<double> elapsed = perfEnd - perfStart;

                std::cout << std::fixed << std::setprecision(0)
                          << "[DataMsg] roadType=" << currentRoadType << ", timestamp=" << msg.header.timestamp
                          << ", numRoads=" << msg.numRoads << ", msgSize=" << msgSize << ", headerSize=" << sizeof(MsgHeader) << ", bodySize=" << msg.header.bodySize << std::endl;
                std::cout << std::setprecision(6)
                          << "[DataMsg] constructionTime=" << elapsed.count() << " sec" << std::endl;
                std::cout << "[DataMsgPerf] candidates="
                          << (currentRoadType == VisRoadType::LINK ? visibleLinks.size() : visibleCells.size())
                          << ", runningVehicles=" << runningVehicleIndex.size()
                          << ", vehicleIndexTime=" << vehicleIndexSeconds
                          << " sec, missingClassLookups=" << missingVehicleIndexCount
                          << ", getVehiclesTime=" << getVehiclesSeconds
                          << " sec, averageSpeedTime=" << averageSpeedSeconds
                          << " sec, otherTime="
                          << std::max(0.0, elapsed.count() - vehicleIndexSeconds -
                                             getVehiclesSeconds - averageSpeedSeconds)
                          << " sec" << std::endl;

                if (truncatedClassRoads > 0) {
                    std::cerr << "[DataMsg] vehicle-class truncation summary: roads="
                              << truncatedClassRoads << ", maxVehicles=" << maxVehiclesOnRoad
                              << ", maxRoad=" << maxVehiclesRoadId
                              << ", classLimit=" << MAX_VEHICLES << std::endl;
                }

                enqueueWrite(&msg, msgSize);
            }
        }

    }

    /**
     * Send periodic status message to VisServer.
     */
    void VisClient::sendStatusMessage(const boost::system::error_code& e) {
        if (shutdownRequested.load()) return;
        if (e) {
            if (e.message() == "Operation canceled") {
                // ignore
                return;
            }

            // an error occurred
            std::cerr << __FUNCTION__ << "() error code : " << e.message() << std::endl;
            return;
        }

        // std::cout << __FUNCTION__ << "() Starting " << std::endl;

        try {
            if (accepting.load() && status.load() == VisClientState::RUNNING) {
                if (progressSnapshot.load() >= 0) {
                    StatusMsg msg = StatusMsg();
                    msg.header = MsgHeader();
                    msg.header.type = MSG_STATUS;

                    const auto p1 = std::chrono::system_clock::now();
                    long timestamp = std::chrono::duration_cast<std::chrono::seconds>(
                            p1.time_since_epoch()).count();
                    msg.header.timestamp = timestamp;

                    msg.status = status.load();
                    msg.progress = (unsigned int) progressSnapshot.load();

                    msg.header.bodySize = sizeof(VisClientState) + sizeof(unsigned int);

                    // std::cout << "msg.size=" << sizeof(msg) << ", header.size=" << sizeof(msg.header) << ", header.type.size=" << sizeof(msg.header.type) << ", header.timestamp.size=" << sizeof(msg.header.timestamp) << ", msg.status.size=" << sizeof(msg.status) << ", msg.progress.size=" << sizeof(msg.progress) << std::endl;

                    std::cout << std::fixed << std::setprecision(0)
                              << "[StatusMsg] timestamp=" << msg.header.timestamp << ", status=" << msg.status
                              << ", progress=" << msg.progress << std::endl;

                    enqueueWrite(&msg, sizeof(MsgHeader) + msg.header.bodySize);
                }
            }

            if (shutdownRequested.load()) return;
            statusTimer->expires_at(statusTimer->expires_at() + boost::posix_time::seconds(statusSleepTime));
            statusTimer->async_wait(strand.wrap(boost::bind(&VisClient::sendStatusMessage, this, boost::asio::placeholders::error)));
        } catch (bad_alloc &bad) {
            cout << "Not enough memory" << endl;
        } catch (exception &exp) {
            cout << "Exception: " << exp.what() << endl;
        }
    }

//    // Stop simulation
//    void VisClient::stopSimulation() {
//        if (status == VisClientState::FINISHED) {
//            cout << this_thread::get_id() << ": Stopping Simulation" << endl;
//            stop();
//        }
//
//        try {
//            stopTimer->expires_at(stopTimer->expires_at() + boost::posix_time::seconds(1));
//            stopTimer->async_wait(strand.wrap(boost::bind(&VisClient::stopSimulation, this)));
//        } catch (bad_alloc &bad) {
//            cout << "Not enough memory" << endl;
//        } catch (exception &exp) {
//            cout << "Exception: " << exp.what() << endl;
//        }
//    }

    /**
     * Send last status message to VisServer.
     */
    void VisClient::sendLastStatusMessage() {
        StatusMsg msg = StatusMsg();
        msg.header = MsgHeader();
        msg.header.type = MSG_STATUS;

        const auto p1 = std::chrono::system_clock::now();
        long timestamp = std::chrono::duration_cast<std::chrono::seconds>(
                p1.time_since_epoch()).count();
        msg.header.timestamp = timestamp;

        msg.status = status.load();
        msg.progress = (unsigned int) progressSnapshot.load();

        msg.header.bodySize = sizeof(VisClientState) + sizeof(unsigned int);

        // std::cout << "msg.size=" << sizeof(msg) << ", header.size=" << sizeof(msg.header) << ", header.type.size=" << sizeof(msg.header.type) << ", header.timestamp.size=" << sizeof(msg.header.timestamp) << ", msg.status.size=" << sizeof(msg.status) << ", msg.progress.size=" << sizeof(msg.progress) << std::endl;

        std::cout << std::fixed << std::setprecision(0)
                  << "[StatusMsg] timestamp=" << msg.header.timestamp << ", status=" << msg.status
                  << ", progress=" << msg.progress << std::endl;

        enqueueWrite(&msg, sizeof(MsgHeader) + msg.header.bodySize);
    }

    /**
     * Copy a packet immediately, then enqueue its write on the socket strand.
     * The shared packet remains alive until async_write completes.
     */
    void VisClient::enqueueWrite(const void* source, std::size_t size) {
        std::lock_guard<std::mutex> submit(submissionMutex);
        if (!accepting.load() || shutdownRequested.load()) return;
        try {
            PacketPtr packet = makePacket(source, size, false);
            if (!packet) {
                requestShutdown(true, "send queue capacity reached; visualization connection failed");
                return;
            }
            // INIT is enqueued immediately in the connection handler, before
            // externally posted DATA can run on this strand.
            if (strand.running_in_this_thread()) enqueueWriteOnStrand(packet);
            else strand.post(boost::bind(&VisClient::enqueueWriteOnStrand, this, packet));
        } catch (const std::exception&) {
            requestShutdown(true, "packet allocation or submission failed");
        }
    }

    void VisClient::enqueueWriteOnStrand(PacketPtr packet) {
        if (transportClosed) return;
        const bool writeInProgress = !writeQueue.empty();
        writeQueue.push_back(packet);
        if (!writeInProgress) {
            startNextWrite();
        }
    }

    void VisClient::startNextWrite() {
        if (writeQueue.empty()) {
            if (draining) closeTransport();
            return;
        }

        PacketPtr packet = writeQueue.front();
        boost::asio::async_write(
                socket,
                boost::asio::buffer(packet->bytes),
                strand.wrap(boost::bind(&VisClient::handleQueuedWrite,
                                        this,
                                        boost::asio::placeholders::error,
                                        boost::asio::placeholders::bytes_transferred,
                                        packet)));
    }

    void VisClient::handleQueuedWrite(const boost::system::error_code& e,
                                      const size_t bytes_transferred,
                                      PacketPtr packet) {
        if (!writeQueue.empty() && writeQueue.front() == packet) {
            writeQueue.pop_front();
        }

        if (e) {
            std::cerr << __FUNCTION__ << "() error code: " << e.message() << std::endl;
            status.store(VisClientState::FAILURE);
            accepting.store(false);
            shutdownRequested.store(true);
            closeTransport();
            return;
        }

        (void)bytes_transferred;
        startNextWrite();
    }

    /**
     * Handle write message.
     */
    void VisClient::handleWrite(const boost::system::error_code& e, const size_t bytes_transferred, std::vector<boost::asio::const_buffer> buffers) {
        //std::cout << __FUNCTION__ << "() SENT message to VisServer: " << bytes_transferred << " bytes" << std::endl;
        buffers.clear();
    }


    void VisClient::start() {
        std::lock_guard<std::mutex> owner(ownerMutex);
        if (io_thd || shutdownRequested.load()) return;
        if (SC == nullptr) {
            status.store(VisClientState::FAILURE);
            shutdownRequested.store(true);
            return;
        }
        try {
            boost::asio::ip::tcp::resolver resolver(io);
            boost::asio::ip::tcp::resolver::query query(remoteHost, std::to_string(remotePort));
            boost::asio::ip::tcp::resolver::iterator endpoints = resolver.resolve(query);
            ioWork.reset(new boost::asio::io_context::work(io));
            status.store(VisClientState::RUNNING);
            boost::asio::async_connect(socket, endpoints,
                strand.wrap(boost::bind(&VisClient::handleConnection, this,
                                       boost::asio::placeholders::error)));
            io_thd.reset(new boost::thread(&VisClient::runIo, this));
        } catch (const std::exception&) {
            accepting.store(false);
            shutdownRequested.store(true);
            status.store(VisClientState::FAILURE);
            closeTransport(); // No I/O thread was started.
            std::cerr << "[VisClient] startup failed" << std::endl;
        }
    }

    void VisClient::runIo() {
        for (;;) {
            try { io.run(); return; }
            catch (const std::exception&) {
                accepting.store(false);
                shutdownRequested.store(true);
                status.store(VisClientState::FAILURE);
                std::cerr << "[VisClient] I/O handler failed" << std::endl;
                closeTransport();
                // Re-enter run to drain cancellation handlers before owner join.
            }
        }
    }

    VisClient::PacketPtr VisClient::makePacket(const void* source, std::size_t size, bool finalStatus) {
        if (source == nullptr || size < sizeof(MsgHeader) || size > sizeof(DataMsg)) return PacketPtr();
        MsgHeader header;
        std::memcpy(&header, source, sizeof(header));
        if (header.bodySize != size - sizeof(MsgHeader)) return PacketPtr();
        const bool dataPacket = header.type == MSG_DATA;
        // Reserve two small control slots for DATA, and one final STATUS slot
        // for ordinary control traffic. All reservations include posted work.
        const std::size_t reserve = finalStatus ? 0 : (dataPacket ? 2 : 1);
        std::lock_guard<std::mutex> lock(queueBudget->mutex);
        if (queueBudget->packets >= QueuePacketLimit - reserve ||
            size > QueueByteLimit - reserve * sizeof(StatusMsg) ||
            queueBudget->bytes > QueueByteLimit - reserve * sizeof(StatusMsg) - size) return PacketPtr();
        PacketPtr packet = std::make_shared<Packet>(size, queueBudget);
        std::memcpy(packet->bytes.data(), source, size);
        return packet;
    }

    void VisClient::requestShutdown(bool failure, const char* reason) {
        accepting.store(false);
        if (failure) status.store(VisClientState::FAILURE);
        else if (status.load() != VisClientState::FAILURE) status.store(VisClientState::FINISHED);
        if (!shutdownRequested.exchange(true)) {
            std::cerr << "[VisClient] " << reason << std::endl;
            try {
                PacketPtr finalPacket;
                if (!failure) {
                    // Serialize against a producer that passed admission just
                    // before accepting became false. Final STATUS follows it.
                    std::lock_guard<std::mutex> submit(submissionMutex);
                    finalPacket = makeFinalStatusPacket();
                    if (!finalPacket) status.store(VisClientState::FAILURE);
                    strand.post(boost::bind(&VisClient::beginShutdown, this, finalPacket));
                } else {
                    strand.post(boost::bind(&VisClient::beginShutdown, this, finalPacket));
                }
            } catch (const std::exception&) {
                status.store(VisClientState::FAILURE);
                // Last-resort thread-safe wakeup if posting itself cannot
                // allocate. The owner joins, cancels and drains below.
                io.stop();
            }
        }
    }

    VisClient::PacketPtr VisClient::makeFinalStatusPacket() {
        StatusMsg msg = StatusMsg();
        msg.header.type = MSG_STATUS;
        msg.header.timestamp = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        msg.header.bodySize = sizeof(VisClientState) + sizeof(unsigned int);
        msg.status = status.load();
        msg.progress = static_cast<unsigned int>(std::max(0, progressSnapshot.load()));
        std::cout << "[StatusMsg] final status=" << static_cast<unsigned int>(msg.status)
                  << ", timestamp=" << msg.header.timestamp << ", progress=" << msg.progress << std::endl;
        return makePacket(&msg, sizeof(msg), true);
    }

    void VisClient::beginShutdown(PacketPtr finalStatus) {
        if (transportClosed) return;
        boost::system::error_code ignored;
        if (statusTimer) statusTimer->cancel(ignored);
        if (dataTimer) dataTimer->cancel(ignored);
        if (!finalStatus) { closeTransport(); return; }
        draining = true;
        shutdownTimer.expires_from_now(boost::posix_time::milliseconds(static_cast<long>(ShutdownGraceMilliseconds)));
        shutdownTimer.async_wait(strand.wrap([this](const boost::system::error_code& error) {
            if (!error) {
                std::cerr << "[VisClient] final STATUS drain deadline; closing connection" << std::endl;
                status.store(VisClientState::FAILURE);
                closeTransport();
            }
        }));
        enqueueWriteOnStrand(finalStatus);
    }

    void VisClient::closeTransport() {
        if (transportClosed) return;
        transportClosed = true;
        boost::system::error_code ignored;
        if (statusTimer) statusTimer->cancel(ignored);
        if (dataTimer) dataTimer->cancel(ignored);
        shutdownTimer.cancel(ignored);
        socket.cancel(ignored);
        socket.shutdown(boost::asio::ip::tcp::socket::shutdown_both, ignored);
        socket.close(ignored);
        writeQueue.clear();
        ioWork.reset(); // Do not io.stop(): canceled handlers must drain.
    }

    void VisClient::stop() {
        if (strand.running_in_this_thread()) {
            requestShutdown(false, "I/O shutdown request");
            return; // Only the external owner joins and destroys the client.
        }
        std::lock_guard<std::mutex> owner(ownerMutex);
        {
            // Block new DATA, then wait for a synchronous frame to release SC.
            accepting.store(false);
            std::lock_guard<std::mutex> build(dataBuildMutex);
            std::lock_guard<std::mutex> submit(submissionMutex);
            accepting.store(false);
            if (!io_thd) {
                shutdownRequested.store(true);
                closeTransport();
            } else if (!shutdownRequested.exchange(true)) {
                status.store(VisClientState::FINISHED);
                PacketPtr finalPacket;
                try { finalPacket = makeFinalStatusPacket(); }
                catch (const std::exception&) {}
                if (!finalPacket) {
                    status.store(VisClientState::FAILURE);
                    std::cerr << "[VisClient] final STATUS admission failed; closing connection" << std::endl;
                }
                try { strand.post(boost::bind(&VisClient::beginShutdown, this, finalPacket)); }
                catch (const std::exception&) {
                    status.store(VisClientState::FAILURE);
                    io.stop();
                }
            }
        }
        if (io_thd) {
            io_thd->join();
            io_thd.reset();
            // Normally runIo already drained everything. If an allocation
            // failure required io.stop(), perform cancellation and drain on
            // the owner only after the I/O thread is gone.
            closeTransport();
            io.reset();
            for (;;) {
                try { io.run(); break; }
                catch (const std::exception&) {
                    status.store(VisClientState::FAILURE);
                    closeTransport();
                }
            }
        }
        // Every callback is drained; cached network pointers are no longer used.
        visibleLinks.clear();
        visibleCells.clear();
        SC = nullptr;
    }

} // end of the namespace
