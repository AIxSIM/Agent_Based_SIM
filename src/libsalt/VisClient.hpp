#ifndef VIS_CLIENT_H
#define VIS_CLIENT_H

#include <float.h>
#include <boost/asio.hpp>
#include <boost/thread.hpp>
#include <boost/scoped_ptr.hpp>
#include <boost/thread/scoped_thread.hpp>
#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>
#include <Controller/SimulationController.h>
#include "VisMsg.h"

namespace SALT {
    class Link;
    class CellInterface;
}

namespace libsalt {

    class VisClient {
    private:
        SALT::SimulationController* SC = nullptr;

        std::string remoteHost = "127.0.0.1";
        // visualization server's port
        int remotePort;
        std::atomic<VisClientState> status { VisClientState::FINISHED };

//        boost::asio::io_service io;
//        boost::asio::io_service::strand strand;
        boost::asio::io_context io;
        boost::asio::io_context::strand strand;
        boost::scoped_ptr<boost::thread> io_thd;
        boost::asio::ip::tcp::socket socket;

        std::unique_ptr<boost::asio::deadline_timer> statusTimer;
        std::unique_ptr<boost::asio::deadline_timer> dataTimer;
        boost::asio::deadline_timer shutdownTimer;
        std::unique_ptr<boost::asio::io_context::work> ioWork;

        // Serialize every socket write and keep packet storage alive until the
        // asynchronous operation completes.
        // Budget includes packets awaiting strand dispatch and the active write.
        struct QueueBudget {
            std::mutex mutex;
            std::size_t packets = 0;
            std::size_t bytes = 0;
        };
        struct Packet {
            std::vector<char> bytes;
            std::shared_ptr<QueueBudget> budget;
            // Construct only while holding budget->mutex.
            Packet(std::size_t size, const std::shared_ptr<QueueBudget>& b)
                : bytes(size), budget(b) {
                ++budget->packets;
                budget->bytes += size;
            }
            ~Packet() {
                std::lock_guard<std::mutex> lock(budget->mutex);
                --budget->packets;
                budget->bytes -= bytes.size();
            }
        };
        typedef std::shared_ptr<Packet> PacketPtr;
        enum { QueuePacketLimit = 32, QueueByteLimit = 4 * 1024 * 1024,
               ShutdownGraceMilliseconds = 250 };
        std::shared_ptr<QueueBudget> queueBudget { std::make_shared<QueueBudget>() };
        std::mutex submissionMutex;
        std::mutex ownerMutex;
        std::mutex dataBuildMutex;
        std::atomic<bool> accepting { false };
        std::atomic<bool> shutdownRequested { false };
        std::atomic<int> progressSnapshot { 0 };
        bool transportClosed = false; // I/O thread, or owner before thread start
        bool draining = false;        // I/O thread only
        PacketPtr makePacket(const void* source, std::size_t size, bool finalStatus);
        PacketPtr makeFinalStatusPacket();
        void runIo();
        void requestShutdown(bool failure, const char* reason);
        void beginShutdown(PacketPtr finalStatus);
        void closeTransport();
        std::deque<PacketPtr> writeQueue;

        // sendDataMessageInternal() can be requested from simulation steps
        // before a previous, expensive request has completed.
        std::atomic<bool> dataMessageRunning { false };

        // SET messages update the viewport on the I/O thread while data
        // messages can be built on a simulation thread.
        std::mutex viewStateMutex;
        std::atomic<unsigned long long> viewRevision { 1 };
        unsigned long long cachedViewRevision = 0;
        std::vector<SALT::Link*> visibleLinks;
        std::vector<SALT::CellInterface*> visibleCells;

        boost::scoped_ptr<boost::thread> stop_thd;

        unsigned int statusSleepTime = 1;
        unsigned int dataSleepTime = 1;

        // holds an inbound data
        char data[1024];
        std::string simulationId;

        // Default viewport for standalone/server-no-response testing.
        // Coordinate convention used by the existing filter:
        // minx=west, miny=north, maxx=east, maxy=south.
        // A later SET message overrides all of these values.
        float minx = 127.362946f;
        float miny = 36.361378f;
        float maxx = 127.376579f;
        float maxy = 36.353737f;
        VisRoadType roadType = CELL;

        static vector<string> tokenizeShape(const string& data, const string& dropped_delim = " ", const string& kept_delim = "");

        void rebuildVisibleRoadCache(VisRoadType currentRoadType,
                                     float currentMinx,
                                     float currentMiny,
                                     float currentMaxx,
                                     float currentMaxy,
                                     unsigned long long currentViewRevision);

        void enqueueWrite(const void* data, std::size_t size);
        void enqueueWriteOnStrand(PacketPtr packet);
        void startNextWrite();
        void handleQueuedWrite(const boost::system::error_code& e,
                               const size_t bytes_transferred,
                               PacketPtr packet);

    public:
        int interval = 1;
        // Called by the simulation owner, never read SC from the I/O thread.
        void updateProgress(int value) { progressSnapshot.store(value); }

        // Starts asynchronous connection to VisServer
        VisClient(SALT::SimulationController* SC_, std::string& remoteHost_, int remotePort_);

        ~VisClient() {
            stop();
        }

        // start threads
        void start();

        void stop();

        // handle completion of connection
        void handleConnection(const boost::system::error_code& e);

        // read messages: set, stop
        void read();

        // handle completion of async_read
        void handleRead(const boost::system::error_code& e, const size_t bytes_transferred);

        // send messages: init, status, data
        void sendInitMessage();
        void sendStatusMessage(const boost::system::error_code& e);
        void sendLastStatusMessage();
        void sendDataMessage(const boost::system::error_code& e);
        void sendDataMessageInternal();
        void stopSimulation();

        // handle completion of async_write
        void handleWrite(const boost::system::error_code& e, const size_t bytes_transferred, std::vector<boost::asio::const_buffer> buffers);

    }; // end of class VisClient

} // end of namespace libsalt
#endif // end of #define VIS_CLIENT_H
