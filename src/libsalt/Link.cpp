/****************************************************************************/
// C++ libsalt.link API implementation
/****************************************************************************/

#include <algorithm>
#include <utils/CoreTrafficState.h>
#include <json/json.h>
#include <Object/NetworkManager.h>
#include <utils/ParserSALT.h>

#include <libsalt/LibsaltDefs.h>
#include "Link.h"
#include "utils/config.h"
#include "Simulation.h"

namespace libsalt {


    namespace {
        struct TrafficRead {
            std::string status,collector;
            std::shared_ptr<const SALT::corestate::CompletedWindow> snapshot;
        };
        TrafficRead readTrafficWindow() {
            TrafficRead r;
            if (Simulation::getSimulationController()==nullptr) {r.status="NOT_LOADED";r.collector="NOT_LOADED";return r;}
            auto c=SALT::corestate::storage().get();
            if (!c) {r.status="COLLECTOR_DISABLED";r.collector="DISABLED";return r;}
            if (!c->valid) {r.status="COLLECTOR_ERROR";r.collector="ERROR";return r;}
            r.collector=c->finished?"STOPPED":"ACTIVE";
            r.snapshot=c->completedWindow();r.status=r.snapshot?"AVAILABLE":"NO_COMPLETED_WINDOW";return r;
        }
        LibsaltLinkTrafficStats trafficRow(const TrafficRead& r,const std::string& id) {
            LibsaltLinkTrafficStats out;out.linkID=id;out.status=r.status;out.collectorStatus=r.collector;
            if (!r.snapshot)return out;
            const auto found=r.snapshot->links.find(id);
            if(found==r.snapshot->links.end())throw std::runtime_error("Link absent from completed C3 snapshot: "+id);
            const auto& x=found->second;out.windowStart=r.snapshot->start;out.windowEndExclusive=r.snapshot->end;out.nominalWindowStart=r.snapshot->nominal;out.samples=r.snapshot->samples;
            out.coverage=x.coverage;out.hasValues=x.hasValues;out.meanResidentAvailable=x.meanResidentAvailable;
            if(x.hasValues){out.linkInflow=x.in;out.linkOutflow=x.out;out.departures=x.depart;out.transferIn=x.transferIn;out.transferOut=x.transferOut;out.terminalArrivals=x.arrive;out.virtualIn=x.virtualIn;out.virtualOut=x.virtualOut;out.residentStart=x.opening;out.residentEnd=x.resident;out.runningQEnd=x.running;out.waitingQEnd=x.waiting;out.receivingQEnd=x.receiving;out.pendingQEnd=x.pending;if(x.meanResidentAvailable)out.meanResident=x.meanResident;}
            return out;
        }
    }
    LibsaltLinkTrafficStats Link::getTrafficStats(const std::string& linkID) {
        auto r=readTrafficWindow();
        if(Simulation::getSimulationController()!=nullptr && Simulation::getNetworkManager()!=nullptr && Simulation::getNetworkManager()->findLinkByID(linkID)==nullptr)
            throw std::runtime_error("Unknown Link: "+linkID);
        return trafficRow(r,linkID);
    }
    LibsaltLinkTrafficStatsWindow Link::getAllTrafficStats() {
        const auto r=readTrafficWindow();LibsaltLinkTrafficStatsWindow out;out.status=r.status;out.collectorStatus=r.collector;
        if(r.snapshot){out.windowStart=r.snapshot->start;out.windowEndExclusive=r.snapshot->end;out.nominalWindowStart=r.snapshot->nominal;out.samples=r.snapshot->samples;out.coverage=r.snapshot->coverage;out.links.reserve(r.snapshot->links.size());for(const auto& x:r.snapshot->links)out.links.push_back(trafficRow(r,x.first));}
        return out;
    }

    SALT::EventState Link::_match_es_to_salt_es(LibsaltEventState es) {
        if (es == LibsaltEventState::PASS) {
            return SALT::EventState::PASS;
        } else if (es == LibsaltEventState::RESTRICT) {
            return SALT::EventState::RESTRICT;
        } else if (es == LibsaltEventState::EVACUATION) {
            return SALT::EventState::EVACUATION;
        } else {
            cout << "Error: Invalid Event State --> Thus, default to PASS" << endl;
            return SALT::EventState::PASS;
        }
    }

    LibsaltEventState Link::_match_salt_es_to_es(SALT::EventState es) {
        if (es == SALT::EventState::PASS) {
            return LibsaltEventState::PASS;
        } else if (es == SALT::EventState::RESTRICT) {
            return LibsaltEventState::RESTRICT;
        } else if (es == SALT::EventState::EVACUATION) {
            return LibsaltEventState::EVACUATION;
        } else {
            cout << "Error: Invalid Event State --> Thus, default to PASS" << endl;
            return LibsaltEventState::PASS;
        }
    }

    // ===========================================================================
    // Getter Implementation
    // ===========================================================================

    std::vector<LibsaltLink>
    Link::getLinkList() {
        std::vector<LibsaltLink> links;
        std::vector<SALT::Link*> rs = Simulation::getNetworkManager()->getLinkList();
        for (SALT::Link* r : rs) {
            LibsaltLink link = LibsaltLink(r);
            links.push_back(link);
        }

        return links;
    }

    std::vector<LibsaltLink>
    Link::getValidLinkList() {
        std::vector<LibsaltLink> links;

        const auto rs = Simulation::getNetworkManager()->getValidLinkList();
        for (auto r: rs){
            LibsaltLink link = LibsaltLink(r);
            links.push_back(link);
        }

        return links;
    }

    LibsaltLink
    Link::getLink(const std::string& linkID) {
        std::vector<LibsaltLink> links = getLinkList();
        LibsaltLink link = std::find(links.begin(), links.end(), linkID).operator*();
        return link;
    }

    std::vector<LibsaltLane>
    Link::getLaneList(const std::string& linkID) {
        std::vector<LibsaltLane> lanes;
        int numLane = Simulation::getNetworkManager()->findLinkByID(linkID)->getNumLane();
        for (int i = 0; i < numLane; i++) {
            LibsaltLane lane = LibsaltLane(linkID, i);
            lanes.push_back(lane);
        }

        return lanes;
    }

    int
    Link::getLength(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getLength();
    }

    int
    Link::getNumLane(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getNumLane();
    }

    int
    Link::getNumSection(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getNumSection();
    }

    float
    Link::getSpeedLimit(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getMySpeedLimit();
    }

    float
    Link::getSumPassed(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getSumPassingCount();
    }

    float
    Link::getAverageWaitingQLength(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getAverageWaitingQLength();
    }

    float
    Link::getAverageWaitingTime(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getAverageWaitingTime();
    }

    float
    Link::getAverageDensity(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getAverageDensity();
    }

    float
    Link::getAverageSpeed(const std::string& linkID) {
        SALT::Link* link = Simulation::getNetworkManager()->findLinkByID(linkID);
        int section = getNumSection(linkID);
        int lane = getNumLane(linkID);
        float sumSpeed = 0.0;
        float avgSpeed = 0.0;
        int numCounts = 0;
        for (int i = 0; i < section; i++) {
            for (int j = 0; j < lane; j++) {
                SALT::CellInterface* cell = link->getCellByIndex(i, j);
                float cellSpeed = cell->getAverageSpeed();
                if (cellSpeed != 0) {
                    sumSpeed += cellSpeed;
                    numCounts++;
                }
            }
        }

        // avgSpeed = sumSpeed / numCells;
        if (numCounts != 0) {
            avgSpeed = sumSpeed / numCounts;
        }
        return avgSpeed;
    }

    float
    Link::getAverageVehicleSpeed(const std::string& linkID) {
        SALT::Link* link = Simulation::getNetworkManager()->findLinkByID(linkID);
        int section = getNumSection(linkID);
        int lane = getNumLane(linkID);
        float sumSpeed = 0.0;
        float avgSpeed = 0.0;
        int numCounts = 0;
        for (int i = 0; i < section; i++) {
            for (int j = 0; j < lane; j++) {
                SALT::CellInterface* cell = link->getCellByIndex(i, j);
                float cellSpeed = cell->getAverageVehicleSpeed();
                if (cellSpeed != 0) {
                    sumSpeed += cellSpeed;
                    numCounts++;
                }
            }
        }

        // avgSpeed = sumSpeed / numCells;
        if (numCounts != 0) {
            avgSpeed = sumSpeed / numCounts;
        }

    //    if (avgSpeed > 100.0) {
    //        std::cout << "linkID=" << linkID << ", avgSpeed=" << avgSpeed << ", counts=" << numCounts << std::endl;
    //    }

        return avgSpeed;
    }

    float
    Link::getSumTravelLength(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getSumTravelLength();
    }

    float
    Link::getSumTravelTime(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getSumTravelTime();
    }

    std::tuple<float, float, float>
    Link::computeWaitingVehicleInfo(const string &linkID, int currentStep, int lastSwitchingTime) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->computeVehWait(currentStep, lastSwitchingTime);
    }

    float
    Link::getAverageVehicleWaitingTime(const string &linkID, int currentStep, int lastSwitchingTime) {
        return get<1>(computeWaitingVehicleInfo(linkID, currentStep, lastSwitchingTime));
    }

    float
    Link::getAverageVehicleWaitingQLength(const string &linkID, int currentStep, int lastSwitchingTime) {
        return get<2>(computeWaitingVehicleInfo(linkID, currentStep, lastSwitchingTime));
    }

    float
    Link::getNumWaitingVehicle(const string &linkID, int currentStep, int lastSwitchingTime) {
        return get<0>(computeWaitingVehicleInfo(linkID, currentStep, lastSwitchingTime));
    }


    int Link::getStateOfWaitingVehicleOverTLSDuration(const string &linkID, int currentStep) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getStateOfWaitingVehOverTLSDuration(currentStep);
    }


    std::tuple<float, float> Link::getCurrentWaitingTimeBaseVeh(const string &linkID, int currentStep) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getWaitingTimeBaseVeh(currentStep);
    }

    float Link::getCurrentAverageWaitingTimeBaseVehicle(const string &linkID, int currentStep) {
        return get<0>(getCurrentWaitingTimeBaseVeh(linkID, currentStep));
    }

    float Link::getCurrentWaitingTimeSumBaseVehicle(const string &linkID, int currentStep) {
        return get<1>(getCurrentWaitingTimeBaseVeh(linkID, currentStep));
    }

    LibsaltCell
    Link::getCellByIndex(const std::string& linkID, int section, int lane) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getCellByIndex(section, lane);
    }

    std::string
    Link::getTrafficSignalState(const std::string& linkID, const std::string& nextLinkID) {
        SALT::Link* nextLink = Simulation::getNetworkManager()->findLinkByID(nextLinkID);
        SALT::TrafficSignalState state = Simulation::getNetworkManager()->findLinkByID(linkID)->getTrafficSignalState(nextLink);
        std::string s;
        if (state == SALT::TrafficSignalState::GREEN) {
            s = "G";
        } else if (state == SALT::TrafficSignalState::WEAK_GREEN) {
            s = "g";
        } else if (state == SALT::TrafficSignalState::RED) {
            s = "r";
        } else {
            // YELLOW
            s = "y";
        }

        return s;
    }

    LibsaltConnection
    Link::getAnyConnectionTo(const std::string& linkID, const std::string& nextLinkID) {
        SALT::Link* nextLink = Simulation::getNetworkManager()->findLinkByID(nextLinkID);
        SALT::Connection* c = Simulation::getNetworkManager()->findLinkByID(linkID)->getAnyConnectionTo(nextLink);
        LibsaltConnection conn = LibsaltConnection(c);
        return conn;
    }

    LibsaltConnection
    Link::getConnectionTo(const std::string& linkID, const std::string& nextLinkID, int fromLane) {
        SALT::Link* nextLink = Simulation::getNetworkManager()->findLinkByID(nextLinkID);
        SALT::Connection* c = Simulation::getNetworkManager()->findLinkByID(linkID)->getConnectionTo(nextLink, fromLane);
        LibsaltConnection conn = LibsaltConnection(c);
        return conn;
    }

    bool
    Link::canReach(const std::string& linkID, const std::string& nextLinkID) {
        SALT::Link* nextLink = Simulation::getNetworkManager()->findLinkByID(nextLinkID);
        return Simulation::getNetworkManager()->findLinkByID(linkID)->canReach(nextLink);
    }

    LibsaltNode
    Link::getFromNode(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getFromNode();
    }

    LibsaltNode
    Link::getToNode(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getToNode();
    }

    std::string
    Link::getSpreadType(const std::string& linkID) {
        SALT::SpreadType type = Simulation::getNetworkManager()->findLinkByID(linkID)->getSpreadType();
        std::string s;
        if (type == SALT::SpreadType::CENTER) {
            s = "CENTER";
        } else {
            s = "RIGHT";
        }
        return s;
    }

    bool
    Link::isExceptionalLink(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->isExceptionalLink();
    }

    bool
    Link::isOutFlowLink(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->isOutFlowLink();
    }

    const::string
    Link::getShape(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getShape();
    }

    LibsaltPosition
    Link::getDirection(const std::string& linkID) {
        LibsaltPosition p;
        SALT::Vector2D direction = Simulation::getNetworkManager()->findLinkByID(linkID)->getDirection();
        p.x = direction.x;
        p.y = direction.y;

        return p;
    }

    int
    Link::getLeftPocket(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getMyLeftPocket();
    }

    int
    Link::getRightPocket(const std::string& linkID) {
        return Simulation::getNetworkManager()->findLinkByID(linkID)->getMyRightPocket();
    }

    LibsaltEventState Link::getACState(const std::string &linkID) {
        auto link = Simulation::getNetworkManager()->findLinkByID(linkID);
        return _match_salt_es_to_es(link->getMyACState());
    }

    void Link::setACState(const std::string &linkID, LibsaltEventState es) {
        auto link = Simulation::getNetworkManager()->findLinkByID(linkID);
        link->setMyACState(_match_es_to_salt_es(es));
    }

    // ===========================================================================
    // Setter Implementation
    // ===========================================================================

} // end of namespace libsalt

/****************************************************************************/