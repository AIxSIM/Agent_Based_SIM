/*
 * VehicleInterface.h
 *
 *  Created on: 2018. 3. 13.
 *      Author: SDJ
 */

#ifndef VEHICLEINTERFACE_H_
#define VEHICLEINTERFACE_H_

#include <utils/config.h>
#include <memory>
#include <cstdint>
#include <iostream>
#include <list>
#include <map>
#include <string>
#include <utility>
#include <Object/NetworkManager.h>


namespace SALT{
class Route;
class CellInterface;
class Link;
class TrafficSignal;

enum class RouteReplacementOutcome {
	NOT_ATTEMPTED,
	CHANGED,
	UNCHANGED,
	DEFERRED_INTERLINK_TRANSFER,
	NO_CANDIDATE,
	CURRENT_CELL_UNRESOLVED,
	VALIDATION_FAILED
};

enum class RerouteWaitState {
	NONE,
	REQUIRED,
	WAITING
};

enum class VirtualTransitState {
	NONE,
	REQUESTED,
	IN_TRANSIT,
	READY_TO_REINSERT,
	REINSERTION_WAIT,
	COMPLETED,
	FAILED,
	RECOVERY_EXHAUSTED
};

enum class VirtualTransitReinsertionValidation {
	NOT_EVALUATED,
	VALID,
	INVALID_STATE,
	SOURCE_CELL_UNRESOLVED,
	TARGET_NOT_FORWARD,
	EXCEPTIONAL_LINK,
	RESTRICTED_LINK,
	CONNECTION_MISSING,
	LANE_INVALID,
	CELL_MISSING,
	EXCEPTIONAL_CELL,
	RESTRICTED_CELL
};

enum class VehicleTerminationReason {
	NONE,
	ARRIVED,
	NO_VALID_ROUTE,
	REROUTE_TIMEOUT,
	TELEPORT_FAILED,
	RECOVERY_LIMIT_EXCEEDED,
	INVALID_ROUTE
};

class VehicleInterface {
	friend class VehicleManager;
public:
	VehicleInterface();
    VehicleInterface(Route* _route, string _departTime, int _routeIndex,  ID _ID);
	VehicleInterface(Route* _route, string _departTime, int _routeIndex,  ID _ID, VehicleClass _class);
    VehicleInterface(Route* _route, string _departTime, int _routeIndex,  ID _ID, VehicleClass _class, VehicleType _type);
//    VehicleInterface(map<RouteSelect,Route*> _routes, string _departTime, int _routeIndex,  ID _ID, VehicleClass _class, VehicleType _type);
	virtual ~VehicleInterface();

	// update function
	virtual void updateStatus(SALTTime nextTime)=0;
	void updateStatusWhenNewCell();
	void updateStatusWhenNewLink();
	void handleStartingLinkException();
	void beginInterLinkTransfer(Link* targetLink);
	void endInterLinkTransfer();
	bool isInterLinkTransferPending() const;
	Link* getPendingArrivalLink() const;

	void clearCellSeries();
	void appendCellPosition(int section, int lane);
	const pair<int, int>& getNextCellPosition();

	// getter / setter
	ID& getMyName()  {	return myID; }
	string& getMyShape()  {	return myShape;	}
	SALTTime getMyDepartTime() const {	return myDepartTime;}
	int getMyCellIndex() const {return myCellIndex;	}
	int getMyLinkIndex() const {return myLinkIndex;	}
	string getRouteString() const;
	int getNextOffsetOfLocalRoute() const;
    Route* getMyRoute() {  return myRoute; }


	Link* getLink(int linkIndex);
	Link* getRouteDepartingLink();
	//	CellInterface* getRouteDepartingCell();
	Link* getNextValidLink();

	Link* getCurrentLink() const;
	//	CellInterface* getCurrentCell();

//	Link* getNextLink(Link* link);
	Link* getJustNextLink();
	Link* getNextLink(int hop);

	Length getMyLength() { return myLength;}

    void setMySpeed(Speed speed) {
	    this->mySpeed = speed;
	}

	Speed getMySpeed() { return mySpeed; }
	VehicleClass getMyClass() {
	    return myClass;
	}

    VehicleType getMyType() {
        return myType;
    }

	void setMyCellIndex(int myCellIndex = -1) {
		this->myCellIndex = myCellIndex;
	}

	void setMyLinkIndex(int myLinkIndex = -1) {
		// FIXME range check
		this->myLinkIndex = myLinkIndex;
	}
	
	Result fixMyLinkIndex(Link* _link);

	void appendMyCellIDMap(int curLinkIndex);

	// utility
	string print(void);
	string getStatusString(void);

	int getMyRouteDepartingLaneIndex() const {
		return myRouteDepartingLaneIndex;
	}

	int getMyRouteDepartingSectionIndex() const {
		return myRouteDepartingSectionIndex;
	}

	bool isOnLastLocalRoute() const;
	string getRemainingRouteOnNextWorker() const;

	tuple<string, string> getboundaryMapKey() const;

	Link* getLastLinkOnLocalRoute() const;

	string getBasicInfo() const;

	const list<Link*>& getMySubNextLinkListCache() const {
		return mySubNextLinkListCache;
	}

	void setMySubNextLinkListCache(const list<Link*>& mySubNextLinkListCache) {
		this->mySubNextLinkListCache = mySubNextLinkListCache;
	}

	CellInterface* getCurrentCell() const {
		return this->myCurrentCell;
	}
	CellInterface* getNextValidCellCache() const {
		return this->myNextValidCell;
	}
	void setNextCellCache(CellInterface* _current, CellInterface* _next){
		this->myCurrentCell = _current;
		this->myNextValidCell = _next;
	}

    std::string getCurrentRemainingRoutes();
    SALT::Result replaceCurrentRoutes(string _linkListString, NetworkManager* networkManagerToRef);

    // passing information
    struct TraversalCompletion {
        Link* link;
        int visit, nextVisit;
        SALTTime enter, exit;
        bool eligible;
        int reason; // 0 eligible, 1 partial origin, 2 interrupted visit
    };
    void beginLinkTraversal(int visit, SALTTime enter, bool fullOrigin);
    TraversalCompletion captureLinkTraversal(Link* link, int nextVisit, SALTTime exit) const;
    bool commitLinkTraversal(const TraversalCompletion& completion);
    void recordEntering(tuple<SALTTime,SALTTime,SALTTime>tEnterTuple, int sectionIndex, int routeIndex);
    void recordWaiting(tuple<SALTTime,SALTTime,SALTTime>tWaitTuple, int sectionIndex);
    void recordLeaving(tuple<SALTTime,SALTTime,SALTTime>tLeaveTuple, int sectionIndex);
    void managePassingInfo();
//    void clearPassingInfo(SALTTime currentStep, int periodLength);

    tuple<float,float> computeWaiting(SALTTime curStep);

    bool isSpecificLinkInMyRoute(ID linkid);

    // For Version4

    map<RouteSelect,string> getMyCandidateRoutes() {
        return this->myCandidateRoutes;
    }

    string getMyCandidateRouteWithPreference(RouteSelect _rtalgorithm);

    SALT::Result setMyCandidateRoutes(RouteSelect _rtalgorithm, string _routeString);

    void cleanMyCandidateRoutes(){
        this->myCandidateRoutes.clear();
    }

    void setMyRSPreference(RouteSelect _rtalgorithm) {
        this->mySelectPref= _rtalgorithm;
    }

	RouteSelect getMyRSPreference() {
        return this->mySelectPref;
    }

    map<int,map<int,tuple<SALTTime,SALTTime,SALTTime>>> getMyPassingInfo(){
        return this->myPassingInfo;
    }

    SALT::Result replaceCurrentRoutesWithPreference(NetworkManager *networkManagerToRef);
	RouteReplacementOutcome getLastRouteReplacementOutcome() const;
	unsigned long long getRouteReplacementOutcomeCount(
			RouteReplacementOutcome outcome) const;
	void requireRerouteWait(SALTTime currentTime);
	void clearRerouteWait();
	RerouteWaitState getRerouteWaitState() const;
	SALTTime getRerouteWaitStartTime() const;
	SALTTime getLastRerouteRetryTime() const;
	unsigned long long getRerouteRetryCount() const;
	bool requestVirtualTransit(SALTTime currentTime, Link* sourceLink,
			Link* targetLink, SALTTime virtualTravelTime);
	bool beginVirtualTransit(SALTTime currentTime);
	bool updateVirtualTransit(SALTTime currentTime);
	bool beginVirtualTransitReinsertion(SALTTime currentTime);
	void completeVirtualTransit(SALTTime currentTime);
	void failVirtualTransit(SALTTime currentTime);
	void exhaustVirtualTransitRecovery(SALTTime currentTime);
	void clearVirtualTransit();
	VirtualTransitState getVirtualTransitState() const;
	SALTTime getVirtualTransitRequestTime() const;
	SALTTime getVirtualTransitStartTime() const;
	SALTTime getVirtualTransitEndTime() const;
	SALTTime getVirtualTravelTime() const;
	SALTTime getLastVirtualTransitReinsertionTime() const;
	unsigned long long getVirtualTransitReinsertionCount() const;
	Link* getVirtualTransitSourceLink() const;
	Link* getVirtualTransitTargetLink() const;
	VirtualTransitReinsertionValidation validateVirtualTransitReinsertion();
	VirtualTransitReinsertionValidation
			getVirtualTransitReinsertionValidation() const;
	CellInterface* getVirtualTransitReinsertionCell() const;
	int getVirtualTransitTargetRouteIndex() const;
	int getVirtualTransitTargetLane() const;
	bool applyVirtualTransitReinsertionPosition();
	bool recordTermination(VehicleTerminationReason reason,
			SALTTime currentTime);
	VehicleTerminationReason getTerminationReason() const;
	SALTTime getTerminationTime() const;

protected:
	// Standby scheduling and ordering are handled by VehicleManager.
	void setMyDepartTime(SALTTime departTime) { myDepartTime = departTime; }
	CellInterface* getCurrentCellForRouteReplacement() const;
	void rebuildRouteDependentState(CellInterface* currentCell);
	void recordRouteReplacementOutcome(RouteReplacementOutcome outcome);
	bool isNextValidLinkRestricted();
	void clearRerouteWaitIfMovementAllowed();

	//	(constant) fixed values during simulation
	//public:
	ID myID;
	//string myType="";
	VehicleClass myClass = PASSENGER; // VehicleClass: Passenger or Bus
    VehicleType myType = COMMON;  // VehicleType: Common or Special (For dealing with the exceptional event)
	string myShape="";
	// TODO - input file doesn't have the below info(length, max speed)
	Length myLength = 5.0; // Passenger: 5m, Bus: 11m

	// max speed is deprecated because
	// almost vehicle can move with 100km/s, and
	// in urban city, speed limits are under 60km/s
	//	Speed myMaxSpeed = 16.6; // static 60km/h -> 16.6m/s


	// (constant) fixed values during sub-simulation
	Route* myRoute=0;
	string myRouteString="";

	SALTTime myDepartTime=-1;
	int myRouteDepartingLinkIndex = -1;
	int myRouteDepartingSectionIndex = -1;
	int myRouteDepartingLaneIndex = -1;


	// (variable) status - position, speed
	int myLinkIndex = -1; // [0,myRoute.size()]
	int myCellIndex = -1; // [0,myCellSeries.size()] //myCellSeries.size()<=link's #sections
	list<pair<int,int>> myCellSeries;
	// Speed mySpeed=-1;
    Speed mySpeed = 0;


	list<Link*> mySubNextLinkListCache; // [ current link, ... next valid link]
//	tuple<CellInterface*, CellInterface*> myNextValidCellCache; // <current cell, next valid cell>
	CellInterface* myCurrentCell=nullptr;
	CellInterface* myNextValidCell=nullptr;
	Link* myPendingArrivalLink=nullptr;
	RouteReplacementOutcome myLastRouteReplacementOutcome =
			RouteReplacementOutcome::NOT_ATTEMPTED;
	map<RouteReplacementOutcome, unsigned long long> myRouteReplacementOutcomeCounts;
	RerouteWaitState myRerouteWaitState = RerouteWaitState::NONE;
	SALTTime myRerouteWaitStartTime = -1;
	SALTTime myLastRerouteRetryTime = -1;
	unsigned long long myRerouteRetryCount = 0;
	VirtualTransitState myVirtualTransitState = VirtualTransitState::NONE;
	SALTTime myVirtualTransitRequestTime = -1;
	SALTTime myVirtualTransitStartTime = -1;
	SALTTime myVirtualTransitEndTime = -1;
	SALTTime myVirtualTravelTime = 0;
	SALTTime myLastVirtualTransitReinsertionTime = -1;
	unsigned long long myVirtualTransitReinsertionCount = 0;
	Link* myVirtualTransitSourceLink = nullptr;
	Link* myVirtualTransitTargetLink = nullptr;
	VirtualTransitReinsertionValidation myVirtualTransitReinsertionValidation =
			VirtualTransitReinsertionValidation::NOT_EVALUATED;
	CellInterface* myVirtualTransitReinsertionCell = nullptr;
	int myVirtualTransitTargetRouteIndex = -1;
	int myVirtualTransitTargetLane = -1;
	VehicleTerminationReason myTerminationReason =
			VehicleTerminationReason::NONE;
	SALTTime myTerminationTime = -1;

	map<int,map<int,tuple<SALTTime,SALTTime,SALTTime>>> myPassingInfo;
    struct TraversalState {
        int entryVisit=-1, finalizedVisit=-1;
        SALTTime entry=-1, finalizedEnter=-1, finalizedExit=-1;
        Link* finalizedLink=nullptr;
        bool fullOrigin=false, interrupted=false, finalizedEligible=false;
        int finalizedReason=-1;
    };
    std::unique_ptr<TraversalState> myLinkTraversal;

    // map[route visit index][absolute Link section] = <enter, wait, leave>.
    // Recording identity does not change when the movement CellSeries is rebased.

    // For Version4
    map<RouteSelect,string> myCandidateRoutes;     // Multiple Routes -->  Agent Behavior Model choose 1 route
    RouteSelect mySelectPref = MINTRVTIME; // RouteSelect: MINTRVTIME, MINDIST, WIDEROAD
};
ostream& operator << (ostream& strm, VehicleInterface& obj);
}
#endif /* VEHICLEINTERFACE_H_ */
