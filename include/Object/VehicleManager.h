/*
 * VehicleManager.h
 *
 *  Created on: 2018. 1. 29.
 *      Author: SDJ
 */

#ifndef OBJECTT_VEHICLEMANAGER_H_
#define OBJECTT_VEHICLEMANAGER_H_

#include <Object/Agent/VehicleInterface.h>
#include <utils/config.h>
#include <iostream>
#include <list>
#include <map>
#include <string>
#include <vector>

#ifdef DISTRIBUTED
#include <comm/SyncMessage.hpp>
#endif


#ifdef ABTS_RUNNINGQ_TIER1_TESTS
namespace SALT { namespace tier1 { struct Access; } }
#endif
namespace SALT{
class Link;
class SimScenarioInfo;
class SimulationController;
class ParserInterface;

class CellInterface;

class VehicleManager {
#ifdef ABTS_RUNNINGQ_TIER1_TESTS
    friend struct SALT::tier1::Access;
#endif

private:
	static VehicleManager* instance;

	VehicleManager(){};

public:
	virtual ~VehicleManager();

	static VehicleManager* getInstance();

	void setBelongingController(SimulationController* sc) { myBelongingController=sc;}

	// build
	Result build(string const& _route_file, SALTTime beginStep, SALTTime endStep, const string& _input_type="SALT");
	Result build(SimScenarioInfo* scenario, bool is_dynamic=true);
	
	// update
	// control pointer to route input file
	void setMyRouteFileListIndex(int _index){ myRouteFileListIndex=_index;	}
	void increaseMyRouteFileListIndex();
	// load from route input file to Vehicle instance
	Result loadVehiclesDynamically(SALTTime interval_start, SALTTime interval_end);
	// get ready to insert vehs to road network
	void fillDepartingVehicleList(SALTTime curStep, list<VehicleInterface*>& departingVehicleListToFill);
	// filter out unrelated vehs
	void filterOutSimulationTimeRange(SALTTime beginStep, SALTTime endStep);
	
	// vehicle state tracking functions
	void addStandByVehicle(VehicleInterface* veh);
	bool setStandByVehicleDepartureTime(const string& vehicleID,
			SALTTime departureTime, SALTTime currentStep);
	void appendRunningVeh(VehicleInterface* veh);
	void appendArrivedVeh(VehicleInterface* veh, SALTTime currentTime, CellInterface* terminalCell=nullptr);
	Result appendTerminatedVeh(VehicleInterface* veh,
			VehicleTerminationReason reason, SALTTime currentTime);
	void clearArrivedVeh(VehicleInterface* veh);
	Result requestVirtualTransit(VehicleInterface* veh, Link* targetLink,
			SALTTime currentTime, SALTTime virtualTravelTime);
	void processVirtualTransit(SALTTime currentTime);
	void recordRestrictedEntryRollback(SALTTime currentTime);
    unsigned long long getRestrictedEntryRollbackCount() const {
        return myRestrictedEntryRollbackCount;
    }
	void configureVirtualTransit(bool enabled, SALTTime retryInterval,
			unsigned long long maxReinsertionAttempts,
			SALTTime maxDuration);
    // O(1) snapshots; running-set membership includes pending/transfer states.
    size_t getStandbyVehicleCount() const { return myStandByVehicleList.size(); }
    size_t getRunningSetVehicleCount() const { return myRunningSet.size(); }
	size_t getVirtualTransitVehicleCount() const {
		return myVirtualTransitVehicles.size();
	}
	unsigned long long getTerminationCount(
			VehicleTerminationReason reason) const;

    Result recordVehicleInfo(VehicleInterface* veh, bool completedPassagesOnly=false);
    Result flushPendingTrajectory();
    Result refreshTrajectoryMap();

	Link* getDepartingLink(VehicleInterface* veh);
    VehicleInterface* getVehicle(const std::string& vehiceID);
	
	// util
	string print(void);
	void printStatus(SCOPE _scope=MACRO);
	string getCurrentVehicleListInfo();

	// export/import (low priority, not fully implemented)
	void exportVehicleList(SALTTime curStep);
	void updateAccordingToDump(string path_to_dump);
	void importVehicleDump(string path_to_dump, NetworkManager* networkManagerToRef);

	list<VehicleInterface*> getStandbyList();
	set<VehicleInterface*> getRunningSet();
	std::vector<int> getRouteReplacementSummary() const;
    map<ID, string> getTotalVehiclesRoute();

    Result completeRecordTrajectory();
    Result writeTrajectoryInfo(SALTTime curStep);
    void setWirteRecord() {
        isWriteRecord = true;
    }
	
#ifdef DISTRIBUTED
	// functions for distributed simulation. not necessary to standalone
	// In the distributed context, "export" stands for send vehs to "another simulation"
	// @ Functions to export vehicle to another worker
	const vector<salt_comm::SyncDataElement>& getExportingSyncDataElmentList() const {
		return exportingSyncDataElementList;
	}
	void registerExportVehicle(VehicleInterface* veh, SALTTime tSent, Link* link);
	void clearExportingSyncDataElementList();

	// @ Functions to import vehicle from another worker
	VehicleInterface* buildVehWithImportInfo(string vehId, string remainingRoute, SALTTime tStart);
	void insertImportingSyncDateElementList(std::vector<salt_comm::SyncDataElement>& importingSyncDataElementList);
#endif

	void clear();
    void reconfig();

    string printVehicleFinalRouteInfo();
    string printVehiclesPassingInfo();

private:
	Result recordTerminationInfo(VehicleInterface* veh);

	SimulationController* myBelongingController;

#ifdef DISTRIBUTED
	// TODO - optimization issue : vector or list?
	vector<salt_comm::SyncDataElement> exportingSyncDataElementList;
#endif
	// attrs related with loading
	string myRouteFileType;
	vector<string> myRouteFileList;
	int myRouteFileListIndex = 0;

	ParserInterface* myParser = nullptr;

	// TODO - optimization issue: change to std::set !!!!!
	list<VehicleInterface*> myStandByVehicleList;
	
	// vehs status tracking
	set<VehicleInterface*> myRunningSet;
	set<VehicleInterface*> myVirtualTransitVehicles;
	bool myVirtualTransitEnabled = false;
	SALTTime myVirtualTransitReinsertionRetryInterval = 1;
	unsigned long long myVirtualTransitMaxReinsertionAttempts = 0;
	SALTTime myVirtualTransitMaxDuration = 0;
	int myEnteredVehicleCnt = 0;
	int myArrivedVehicleCnt = 0;
	unsigned long long myRestrictedEntryRollbackCount = 0;
	SALTTime myRestrictedEntryRollbackLastTime = -1;
	unsigned long long myRestrictedEntryRollbackLastTimeCount = 0;
	map<VehicleTerminationReason, unsigned long long> myTerminationCounts;

    map<ID, string> myVehiclesRouteInfo;
    // Vehicle + route visit seq is the identity; Link IDs may repeat.
    map<ID, map<int, tuple<ID, SALTTime, SALTTime>>> myVehiclesTrajectory;
    std::set<ID> myTrajectoryRecordFailures;
    std::map<ID,int> myTrajectorySerializedThrough;
    bool myFinalTrajectoryCollected = false;
    bool myTrajectoryRollbackUnconfirmed = false;



    RouteSelect myRoutePref=MINTRVTIME;    // Temporarily, define in this class
    string myOutputDir;
    string myOutputPrefix;
    string mySimID;

    string myPeriodicFileFullPath="";

    string myPeriodicOutputHeader = "vehID,linkID,seq,enterTime,leaveTime\n";    // for V3
    string myPeriodicOutputBuffer="";

    std::ofstream* myPeriodicOutputFileStream=NULL;
	std::ofstream* myTerminationOutputFileStream = NULL;

    SALTTime myBeginTime;
    SALTTime myEndTime;

    //Temporarilly
    int myNumVeh = 0;
    bool isWriteRecord = true;

private:
    // Per trajectory lifecycle; no public API or Scenario contract change.
    bool myIncompleteOptionRead = false;
    bool myIncompleteOptionValid = true;
    bool myExportFinalIncomplete = false;
    using FinalIncompleteVisit = std::pair<int, std::tuple<ID, SALTTime, SALTTime>>;
    std::map<ID, FinalIncompleteVisit> myFinalIncompleteVisits;
    Result stageFinalIncompleteVisits(SALTTime observationStep);


};


ostream& operator << (ostream& strm, VehicleManager& obj);
}
#endif /* OBJECTT_VEHICLEMANAGER_H_ */
