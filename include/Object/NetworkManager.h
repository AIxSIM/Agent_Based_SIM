/*
 * NetworkManager.h
 *
 *  Created on: 2018. 1. 30.
 *      Author: SDJ
 */

#ifndef NETWORKMANAGER_H_
#define NETWORKMANAGER_H_

#ifdef ABTS_RUNNINGQ_INTEGRATION_TESTS
namespace SALT { namespace tier1 { struct IntegrationAccess; } }
#endif

//#include <iostream>

#include <Object/Network/CellInterface.h>
#include <Object/Network/Connection.h>
#include <Object/Network/Link.h>
#include <Object/Network/Node.h>
#include <utils/config.h>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>


#ifdef ABTS_RUNNINGQ_TIER1_TESTS
namespace SALT { namespace tier1 { struct Access; } }
#endif
namespace SALT{

class SimScenarioInfo;

struct ConnectionKey {
    std::string fromLinkID;
    std::string toLinkID;
    int fromLane = -1;
    int toLane = -1;

    ConnectionKey() = default;
    ConnectionKey(const std::string& _fromLinkID,
                  const std::string& _toLinkID,
                  int _fromLane,
                  int _toLane)
        : fromLinkID(_fromLinkID),
          toLinkID(_toLinkID),
          fromLane(_fromLane),
          toLane(_toLane) {}

    bool operator<(const ConnectionKey& other) const {
        return std::tie(fromLinkID, toLinkID, fromLane, toLane)
             < std::tie(other.fromLinkID, other.toLinkID,
                        other.fromLane, other.toLane);
    }

    bool operator==(const ConnectionKey& other) const {
        return fromLinkID == other.fromLinkID
            && toLinkID == other.toLinkID
            && fromLane == other.fromLane
            && toLane == other.toLane;
    }
};

struct ConnectionOwnershipRecord {
    Connection* effectiveConnection = nullptr;
    bool baseOwned = false;
    bool attached = false;
    std::set<std::string> eventOwners;
};

class NetworkManager {
#ifdef ABTS_RUNNINGQ_INTEGRATION_TESTS
    friend struct SALT::tier1::IntegrationAccess;
#endif
#ifdef ABTS_RUNNINGQ_TIER1_TESTS
    friend struct SALT::tier1::Access;
#endif

private:
	static NetworkManager* instance;

	NetworkManager(){};

public:
	static NetworkManager* getInstance(); // access to NetworkManager (singleton)

	Result build(SimScenarioInfo* scenario);

	// core function
	Result build(string const& _node_file, string const& _link_file, string const& _connection_file, string const& _input_type="SALT");

	virtual ~NetworkManager();

public:
    void clear();
	Result registerNode( Node* _node);
	Result registerLink( Link* _link);
	Result registerConnection(Connection* _connection);

	//	assign link->prevLinkList, nextLinkList according to connection info
	Result buildLinkGraph(void);
	// generate cell based on lane, section, cell params
	Result buildCellGraph(void); 
	
	// status
	string print(void);
	void printStatus(SCOPE _scope=MACRO);

	// util
	Node* findNodeByID(string id);
	Link* findLinkByID(string id);

	// active cell mngt
	void insertActiveCell(CellInterface* _cell);
	void refreshActiveCellSet();
	const bool testActiveSet() const;

	// @return sample value from uniform distribution [minCellLength, cellLength]
	int getRandomLength(int cellLength);
	bool getTrueWithProb(float prob);
	int getRandomNumber(int low,int high);

	// information needed for visualization
	string getNodeShape(string nodeID);
	string getNodeShape(Node* _node);
	string getLinkShape(string linkID);
	string getLinkShape(Link* _link);

	map<string, string> getNodeShapeList();
	map<string, string> getLinkShapeList();

	// getter
	const std::vector<Node*>& getNodeList() const { return myNodeList;	}
	const std::vector<Link*>& getLinkList() const {	return myLinkList;	}
	const std::vector<Connection*>& getConnectionList() const {	return myConnectionList; }
	const std::vector<CellInterface*>& getCellList() const { return myCellList;	}
	
	const set<CellInterface*>& getMyActiveCellSet() const {	return myActiveCellSet;	}

	const std::vector<Link*>& getValidLinkList() const{	return myValidLinkList;	}
	const std::vector<CellInterface*>& getValidCellList() const{ return myValidCellList; }
		
	void importVehicleDump(string path_to_dump);

    void reconfig();

	//process event with add connection on existing network
	Result reflectAddConnection(Connection* _connection);
	Result attachEventConnection(const std::string& _eventID,
	                             const std::string& _fromLinkID,
	                             const std::string& _toLinkID,
	                             int _fromLane,
	                             int _toLane);
	Result detachEventConnection(const std::string& _eventID,
	                             const std::string& _fromLinkID,
	                             const std::string& _toLinkID,
	                             int _fromLane,
	                             int _toLane);

    ConnectionKey makeConnectionKey(Connection* _connection) const;
    const ConnectionOwnershipRecord* findConnectionOwnership(
        const ConnectionKey& _key) const;
    size_t getConnectionOwnershipCount() const {
        return myConnectionOwnership.size();
    }
    bool validateConnectionOwnershipState() const;
private:
    void initializeBaseConnectionOwnership();
    void refreshTrafficSignalSuspension(Node* _viaNode);
    Result reportConnectionMutationValidation(
        const std::string& _action, const ConnectionKey& _key) const;
	// obj list
	vector<Node*> myNodeList;
	vector<Link*> myLinkList;
	vector<Connection*> myConnectionList;
	vector<CellInterface*> myCellList;

	// valid link, cell list
	vector<Link*> myValidLinkList;
	vector<CellInterface*> myValidCellList;

	// obj getter using id
	map<string, Node*> myNodeMap;
	map<string, Link*> myLinkMap;

    // Full lane-level identity -> base/event ownership state.
    map<ConnectionKey, ConnectionOwnershipRecord> myConnectionOwnership;

	// active cell is a cell that has at least one vehicle.
	set<CellInterface*> myActiveCellSet;

	Length myMinCellLength = -1; // initialized by scenario
	//	Length maxCellLength = 30.0; // not used.
	Length myVehicleLength = -1;

	// FIXME - convert to global variable
	RandomGenerator* myRandomGenerator = NULL;
};

ostream& operator << (ostream& strm, NetworkManager& obj);
}
#endif /* NETWORKMANAGER_H_ */
