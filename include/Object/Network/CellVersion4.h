//
// Created by Hyewon Song on 25. 7. 2.
//

#ifndef SALT_CELLVERSION4_H
#define SALT_CELLVERSION4_H


#include <Object/Network/CellInterface.h>
#include <utils/config.h>
#include <string>
#include <tuple>

namespace SALT{
    namespace version4{

        enum class VEH_HANDLE_TYPE{
            GO_ON,
            POP,
            EXPORT,
            ERROR
        };

        enum class MovementFailureReason {
            NONE,
            END_OF_ROUTE,
            CONNECTION_MISSING,
            LANE_CONNECTION_MISSING,
            EXCEPTIONAL_CHAIN_BROKEN,
            NEXT_CELL_MISSING,
            ROUTE_INVALID
        };


        class Cell : public SALT::CellInterface {
        public:
            Cell(Link* _link,  int _len, int _row, int _col, bool _myExceptionFlag=false, Length _vehLen=5.0f);
            virtual ~Cell();

            virtual void executeVehInsert(VehicleInterface* veh, SALTTime tDepart);

            virtual void executeVehPop(SALTTime t, RunTupleType _running_tuple);
            virtual void executeVehMove(SALTTime tStartWaiting, RunTupleType _running_tuple);
#ifdef DISTRIBUTED
            void executeVehSendInterSimulation(SALTTime tSent, WaitTupleType _wait_tuple);
#endif
            virtual bool executeVehSend(SALTTime t, WaitTupleType _wait_tuple);


            virtual void rollbackVehSend(SALTTime t);
            virtual void executeVehReceive(SALTTime tEnterTime);
            virtual void executeVehDepart(SALTTime tDepart);



            bool isEndOfLocalRoute(VehicleInterface* veh);
            bool isEndOfGlobalRoute(VehicleInterface* veh);
            bool isNormalArrival(VehicleInterface* veh);
            MovementFailureReason getMovementFailureReason(VehicleInterface* veh);

            VEH_HANDLE_TYPE getHowToHandle(VehicleInterface* veh);
            VEH_HANDLE_TYPE getHowToHandleStandalone(VehicleInterface* veh);
            VEH_HANDLE_TYPE getHowToHandleDistributed(VehicleInterface* veh);

            virtual Result insertRunningQ(VehicleInterface* v, SALTTime t);
            virtual Result insertPendingQ(VehicleInterface* v, SALTTime t);
            virtual Result insertReceivingQ(VehicleInterface* v, SALTTime tStartWaiting, CellInterface* fromCell);
            virtual Result insertWaitingQ(VehicleInterface* v, SALTTime t,bool insertToBack=true);

            virtual void updateStatus();
            virtual string getStatusString();

            virtual void preprocess(SALTTime t);
            virtual void process(SALTTime t);
            virtual void postprocess(SALTTime t);

            bool validateVehicle(VehicleInterface* veh);

            void tryVehMove(SALTTime t);
            void tryVehSend(SALTTime t);
            void tryVehReceive(SALTTime tEnterTime);
            void tryVehDepart(SALTTime tStartRunning);
            SALTTime computeLeavingTime(VehicleInterface* v, SALTTime currentTime);


            void tryVehSendDistributed(SALTTime t);
            void tryVehSendSingle(SALTTime t);

            // void tryVehSendSingleNew(SALTTime t);

        private:
            NetworkManager* myNM;

        };

    }
}


#endif //SALT_CELLVERSION4_H
