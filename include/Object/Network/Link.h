/*
 * Link.h
 *
 *  Created on: 2018. 1. 29.
 *      Author: SDJ
 */

#ifndef OBJECTT_EDGE_H_
#define OBJECTT_EDGE_H_

#include <utils/config.h>
#include <memory>
#include <cstdint>
#include <list>
#include <map>
#include <set>



#ifdef ABTS_RUNNINGQ_TIER1_TESTS
namespace SALT { namespace tier1 { struct Access; } }
#endif
namespace SALT{
class Node;
class Connection;
class CellInterface;
class VehicleInterface;

class Link {
#ifdef ABTS_RUNNINGQ_TIER1_TESTS
    friend struct SALT::tier1::Access;
#endif

public:
	Link();
	Link(Node* _fromNode, Node* _toNode);
//	Link(ID _ID, Node* _fromNode, Node* _toNode, int _numLanes, string _info);
//	Link(ID _ID, Node* _fromNode, Node* _toNode, int _numLanes, string shape, string spreadType, string _info, float _len=-1.0f);
//	Link(string _ID, string _fromNode, string _toNode, string _numLanes, string _info);
//	Link(ID _ID, Node* _fromNode, Node* _toNode, int _numLanes,	string shape, float _speedLimit, string spreadType, string _info, float _len=-1.0f);
	Link(ID _ID, Node* _fromNode, Node* _toNode, int _numLanes,	string shape, float _speedLimit, string spreadType, string _info, float _len=-1.0f, int _left_pocket=-1, int _right_pocket=-1);
	virtual ~Link();

	void addNextLink(Link* _link, Connection* _connection);
	bool removeNextLink(Link* _link, Connection* _connection);
	bool hasNextConnection(Link* _link, Connection* _connection) const;
    std::vector<Link*> getNextLinks();
	void addCell(int sectionIdx,int lane, CellInterface* _cell);

	CellInterface* getCellByIndex(int sectionIdx, int lane);
	void determineCellSeries(VehicleInterface* veh, int departingCellRow, int departingCellCol, Link* nextLink);


	// functions that manages vehicle on link
	CellInterface* insertVehicle(VehicleInterface* veh, SALTTime t,int lane);
	CellInterface* pendVehicle(VehicleInterface* veh, SALTTime t,int lane);
	void appendOnVeh(VehicleInterface* veh);
	void removeOnVeh(VehicleInterface* veh);

	// traffic signal related functions
	TrafficSignalState getTrafficSignalState(Link* nextLink);
	Connection* getAnyConnectionTo(Link* nextLink);
	Connection* getConnectionTo(Link* nextLink, int fromLane);
	Connection* getFirstConnectionTo(Link* nextLink) const;
	bool canReach(Link* nextLink);

	string getStatusString();

	// @Getter functions for rendering
	ID getID(){ return myID; }
	Node* getFromNode(){return myFromNode;	}
	Node* getToNode(){	return myToNode;	}
	// link[section_index][lane_index] is cell
	int getNumLane(){ return myNumLanes; }
	int getNumSection() const {	return myNumSections;	}
	SpreadType getSpreadType() const {	return mySpreadType;	}

	Length getLength() const {	return myLength;	}

	//@brief returns the series of coordinates
	// every gap b\w coordinates is blank space(i.e. " ")
	// @case1 - no optional attribute 'shape' on "link" tag
	//		--> return "x1,y1 x2,y2" (fromNodeShape toNodeShape)
	// @case2 - optional attribute 'shape' exists
	//		--> return "x_from,y_from x_middle1,y_middle1 .... x_to,y_to" (fromNodeShape,myShape,toNodeShape)
	string getShape();

    int getNumVehicles();
    std::vector<std::string> getVehicles();

	void setNumSection(int _numSections = 0) {
		this->myNumSections = _numSections;
	}

	Speed getMySpeedLimit() const {	return mySpeedLimit;}

	bool isExceptionalLink(){return myExceptionFlag;}
	void setAsExceptionalLink(){
		myExceptionFlag = true;
	}

	bool isOutFlowLink() const {
		return myFlagOutFlow;
	}
	bool isSimulatable(){ return flagSimulatable; }

	Vector2D computeConnectionDirection(const Link & l) const;
	std::string computeConnectionRotation(const Link & l) const;

	const Vector2D& getDirection() const {
		return myDirection;
	}

	tuple<string, string> getBorderMapKey() const;

	const map<int, map<int, CellInterface*> >& getCell2DMap() const {
		return myCellMap;
	}

	// passing information
	void recordVehicleEntering(VehicleInterface* veh,SALTTime tEnter);
	void recordVehicleLeaving(VehicleInterface* veh,SALTTime tLeave);
	void eraseVehiclePassingInfoForVirtualTransit(VehicleInterface* veh);
	void clearVehiclePassingInfo(SALTTime currentStep, int periodLength);


    struct TraversalSnapshot { uint64_t count=0, seconds=0; };
    void enableLinkTraversal(SALTTime begin,SALTTime end,int period);
    bool linkTraversalEnabled() const { return bool(myLinkTraversal); }
    void addLinkTraversal(SALTTime exit,uint64_t seconds);
    TraversalSnapshot snapshotLinkTraversal(SALTTime start,SALTTime end) const;
    void commitLinkTraversalWindow(SALTTime start,SALTTime end);
    bool hasPendingLinkTraversal() const;
	void computePeriodicValue();
	void computePeriodicValueV3(SALTTime currentStep, int periodLength);
	void computeSpeed();
	void computeSpeedV2();
	void computeSpeedV2(SALTTime currentStep, int periodLength);
	void computeVehicleCountAndDensity();
	void computePassed();
	void computeWait();

	//@return tuple(NumOfWaitingVehicles, AverageVehicleWaitingTime, AverageVehicleWaitingQLength)
	tuple<float,float,float> computeVehWait(SALTTime currentStep, SALTTime lastSwitchingTime);

	int getStateOfWaitingVehOverTLSDuration(SALTTime currentStep);
	tuple<float,float> getWaitingTimeBaseVeh(SALTTime currentStep);

	void setAverageDensity(float myAverageDensity = 0.0f) {
		this->myAverageDensity = myAverageDensity;
	}

	float getAverageSpeed() const {
		return myAverageSpeed;
	}

	void setAverageSpeed(float myAverageSpeed = -1.0f) {
		this->myAverageSpeed = myAverageSpeed;
	}

	float getAverageWaitingQLength() const {
		return myAverageWaitingQLength;
	}

	void setAverageWaitingQLength(float myAverageWaitingQLength = 0.0f) {
		this->myAverageWaitingQLength = myAverageWaitingQLength;
	}

	float getAverageWaitingTime() const {
		return myAverageWaitingTime;
	}

	void setAverageWaitingTime(float myAverageWaitingTime = 0.0f) {
		this->myAverageWaitingTime = myAverageWaitingTime;
	}

	unsigned long long getOutputPassedCount() const { return myPassedP + myPassedA - myPassedJ; }
    unsigned long long getPassedP() const { return myPassedP; }
    unsigned long long getPassedA() const { return myPassedA; }
    unsigned long long getPassedJ() const { return myPassedJ; }
    int getPassedLaneCount() const {
#ifdef EXCLUDE_LEFT_TURN
        return myNumLanes - 1;
#else
        return myNumLanes;
#endif
    }
    float getSumPassingCount() const {
		return mySumPassed;
	}

	void setSumPassed(float mySumPassingCount = 0.0f) {
		this->mySumPassed = mySumPassingCount;
	}

	float getNumOfWaitingVehicle() const {
	    return myNumWaitingVehicle;
	}

	void setNumOfWaitingVehicle(float myNumWaitingVehicle = 0.0f) {
	    this->myNumWaitingVehicle = myNumWaitingVehicle;
	}

	float getAverageVehicleWaitingTime() const {
	    return myAverageVehWaitingTime;
	}

	void setAverageVehicleWaitingTime(float myAverageVehWatingTime = 0.0f) {
	    this->myAverageVehWaitingTime = myAverageVehWatingTime;
	}

	float getAverageVehicleWaitingQLength() const {
	    return myAverageVehWaitingLength;
	}

	void setAverageVehicleWaitingQLength(float myAverageVehWaitingQLength = 0.0f) {
	    this->myAverageVehWaitingLength = myAverageVehWaitingQLength;
	}

	//	float getAverageSpeed() const { return myAverageSpeed; }
//
////	float getSumNumVehs() const { return myObservedVehCount; }
////	float getAverageNumVehs() const { return myAverageNumVehs; }
	float getAverageDensity() const { return myAverageDensity; }
//	float getSumPassingCount() const  { return mySumPassingCount; }
//
//	float getSumWaitingQLength() const { return myObservedWaitingQLength; }
//	float getAverageWaitingQLength() const { return myAverageWaitingQLength; }
//	float getAverageWaitingTime() const { return myAverageWaitingTime; }
	float getSumTravelLength() const {	return mySumTravelLength;	}
	float getSumTravelTime() const {	return mySumTravelTime;	}

	int getMyLeftPocket() const {
		return myLeftPocket;
	}

	int getMyRightPocket() const {
		return myRightPocket;
	}

    void reconfig();

    EventState getMyACState() {
        return myACState;
    }

    void setMyACState(EventState state) {
        this->myACState = state;
    }



private:
	static RandomGenerator* myRandomGenerator;
	ID myID;

	Node* myFromNode=nullptr;
	Node* myToNode=nullptr;

	Length myLength=-1;
	int myNumLanes=0;

	Speed mySpeedLimit= -1; // (m/s)

	SpreadType mySpreadType=SpreadType::CENTER;

	int myLeftPocket = -1;
	int myRightPocket = -1;

	map<Link*, list<Connection*>> myMapNextLink2Connection;
	map<Link*, list<int>> myMapNextLink2Lane;
	int myNumSections = 0;
	// too short links are exceptional links
	bool myExceptionFlag = false;

	// is this link out-flow (inside-node --> outside-node)
	bool myFlagOutFlow = false;

	// to check data error
	bool flagSimulatable=true;

	// directional (unit) vector of this link
	Vector2D myDirection;

	// @usage: myCellMap[section][lane]
	// lane : rightmost->leftmost / section : upstream->downstream
	map<int,map<int,CellInterface*>> myCellMap;

	// map[veh id] =  <entered time, leaved time>
	map<string, tuple<SALTTime,SALTTime>> myVehiclePassingInfo;
    using LinkPassingRecord = std::pair<const std::string, tuple<SALTTime,SALTTime>>;
    std::list<LinkPassingRecord> myCompletedPassingInfo;



//	list<VehicleInterface*> myOnVehicleList;

	// traffic state measure
	unsigned long long myPassedP=0, myPassedA=0, myPassedJ=0;
    struct TraversalAggregate {
        SALTTime begin=0,end=0,next=0,bucket=-1;
        int period=0;
        uint64_t count=0,seconds=0;
    };
    std::unique_ptr<TraversalAggregate> myLinkTraversal;
	float mySumPassed=0.0f;
	float myAverageSpeed= -1.0f;
	float myAverageDensity = 0.0f;
	float myAverageWaitingQLength = 0.0f;
	float myAverageWaitingTime = 0.0f;

//	//@libsalt wating vehicle information
	float myNumWaitingVehicle = 0.0f;
	float myAverageVehWaitingTime = 0.0f;
	float myAverageVehWaitingLength = 0.0f;

	// speed version 2
	float mySumTravelLength = 0;
	float mySumTravelTime = 0;

    EventState myACState = PASS;

//
//	float myObservedVehCount = 0.0f;
//	float myAverageNumVehs = 0.0f;
//
//
//
//
//	float myObservedWaitingQLength = 0.0f;



public:
	string myShape="";
	string myInfo="";


};
}

#endif /* OBJECTT_EDGE_H_ */
