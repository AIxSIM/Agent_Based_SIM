//
// Created by Hyewon Song on 2023/11/23.
//

#ifndef SALT_ROUTER_H
#define SALT_ROUTER_H

#include <limits.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <sstream>
#include <boost/filesystem.hpp>
#include <iostream>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <random>
#include <algorithm>
#include <ctime>
#include <iomanip>
#include <list>
#include <unordered_map>
#include <unordered_set>


#include <utils/config.h>
#include <utils/etc.h>
#include "tinyxml.h"
#include "json/json.h"
#include "CSVReader.h"
#include "CSVWriter.h"
#include "Router/CalibrationRuntime.h"
#include "Router/AnalyticalTrafficModel.h"

typedef std::chrono::high_resolution_clock Clock;

using namespace std;

#define DEAD_END "dead_end"

namespace SALT
{
    class SimulationController;
    class Node;
    class Link;
    class VehicleInterface;
    class VehicleManager;
    class NetworkManager;

    // ROUTING_NAME
    // -----------------------------------------------
    // UNKN (UNKowN) 모름
    // SPXX (Shortest Path) 최단거리                    : R0 = length
    // STXX (Shortest Time) 정적 최소시간 	            : R1 = length / speedLimit
    // DTXX (Dynamic shortest Time + XX) 동적 최소시간	: R2 = length / averageSpeed
    // DTST (Dynamic shortest Time + Shortest Time) 동적 최소시간 + 정적 최소시간) 	: R3 = (R2 * w2) + (R1 * w1), 0.0<=w<=1.0, w1+w2=1.0
    // DTWR (Dynamic shortest Time + Wide Road) 동적 최소시간 + 대로우선) 	: R4 = (R2 * w2) + (R2/numLanes * w3), 0.0<=w<=1.0, w2+w3=1.0
    // DTNR (Dynamic shortest Time + Narroe Road) 동적 최소시간 + 소로우선) 	: R5 = (R2 * w2) + (R2*numLanes * w3), 0.0<=w<=1.0, w2+w3=1.0
    //enum ROUTING_TYPE {SPXX, STXX, DTXX, DTST, DTWR, DTNR};//2025
    //enum class RouteSelect {UNKN, SPXX, STXX, DTXX, DTST, DTWR, DTNR};//2025
    //enum RouteSelect {
    //    MINTRVTIME,
    //    MINTRVDIST,
    //    WIDEROAD
    //};

    enum class RoterInputType {UNKN, OD, TRIP, ROUTE};//2025
    enum class RoterOutputType {UNKN, TRIP, ROUTE};//2025

    typedef string node_id_t;
    typedef string edge_id_t;
    typedef string vds_id_t;

    //------------------2026 BEGIN

    struct config_info
    {
        string scenario_id;
        float time_begin;
        float time_end;

        string input_fileType;
        string input_node;
        string input_link;
        string input_connection;
        string input_trafficLightSystem;
        string input_route;

        string region_target;
        string day_target;
        string hour_target;
        string taz_target;
        string vds_target;
        string zone2taz;
        string vds2stdlink;
        string od_raw;
        string vds_raw;
        string vds_raw_dir;
        string od_raw_target;
        string vds_raw_target;

        string od_matrix;
        string t_od_matrix;
        int OCCURENCE; //10000
        float TRUNC; //0.01 = 10%

        string trip_data;
        string vds_table;
        string vds_renewal;
        string renew_ulsan_1h_from_5min;

        int dua_sec_period; // 2025
        string dua_statistics;

        std::vector<string> routing_type;//2025

        string taz_edges_event;//2025
        string od_matrix_event;//2025
        string trip_event_received;

        string router_begin_input;//2025
        string router_end_output;//2025

        string target_time_begin;//2025
        string target_time_end;//2025

        string calibration_target;//2026 VOLUME|SPEED
        float result_mape_max;//2026 : mape <= 0.1 
        float result_rsquare_min;//2026 : rsquare >= 0.95
        string calibration_raw;//2026 busan&ulsan jj&gg info&stat 
        string calibration_point_link_map;//2026
        string calibration_section_link_map;//2026
        string calibration_point_exclude;//2026
        string calibration_section_exclude;//2026
        string calibration_state_50;//2026
        string speed_state_mode = "REAL";//2026 REAL|SIM

        int bin_size;//2026
        int local_range;//2026
        int min_data_count;//2026
        int min_point_count;//2026
        float sensitive_spd_per_100;//2026
        float sensitive_rsquare;//2026
        float free_flow_position;//2026
        float saturated_position;//2026

        float parameter_minCellLength;
        float parameter_vehLength;
        string output_fileDir;
        int output_period;
        string output_level;
        int output_save;
        string with_via;

        string route_trips;
    };
    struct trip_info
    {
        int id;
        double departtime;
        string from;
        string to;
        string via;
        string vehicleClass; //2025
        string algorithm; //2025

        // 2026 Calibration
        bool calibration_injection = false;
        int calibration_stage = 0;          // 0=BASE, 1=1차, 2=2차
        string calibration_target;          // FACILITY_ID

    };
    struct injection_candidate_info
    {
        string link_id;
        int hop;
        double distance;
    };
    struct point_residual_info
    {
        int real_q;
        int sim_q;
        int residual_q;

        double ape;
        bool abnormal;

        bool valid;

        point_residual_info()
            : real_q(0),
            sim_q(0),
            residual_q(0),
            ape(0.0),
            abnormal(false),
            valid(false)
        {
        }
    };
    struct calibration_section_link_info
    {
        string city_cd;
        string section_id;

        int link_seq;

        string link_id;
        string link_role;
    };
    struct section_real_hour_info
    {
        double real_spd;
        bool valid;

        section_real_hour_info()
            : real_spd(0.0),
            valid(false)
        {
        }
    };
    struct section_sim_hour_info
    {
        string city_cd;
        string section_id;

        int hour;

        int start_q;
        int end_q;

        double sim_q;
        double sim_spd;
        double md_density = 0.0;
        double md_queue = 0.0;

        double total_length;
        double total_travel_time;

        bool valid;
        string invalid_reason;

        string status;  // VALID / VALID_WITH_SHORT_SKIP / INVALID

        double physical_length = 0.0;
        double used_length = 0.0;

        double skipped_short_length = 0.0;
        double skipped_ratio = 0.0;

        int skipped_short_count = 0;

        vector<string> skipped_short_links;

        section_sim_hour_info()
            : hour(-1),
            start_q(0),
            end_q(0),
            sim_q(0.0),
            sim_spd(0.0),
            total_length(0.0),
            total_travel_time(0.0),
            valid(false)
        {
        }
    };

    //------------------2026 END


    struct path_info
    {
        std::string path;
        double distance;
    };
    struct dua_statistics_info
    {
        int currentStep=0;
        int LINK_INF_COUNT=0;
        int StandbyList;
        int RunningSet;
        int O_P_D=0; // ReRoute 대상 갯수 = StandbyList + RunningSet ::: StandbyList는 3600초(1시간) 이후까지 적재하고 있음.
        int O_D = 0; // StandbyList에서 재할당된 것 갯수
        int P_D = 0; // RunningSet에서 재할당된 것 갯수
        int SKIP_TOT = 0;
        int SKIP_VehicleInterface_NULL = 0;
        int SKIP_CurrentLink_NULL = 0;
        int SKIP_NextValidLink_NULL = 0;
        int SKIP_NextValidLink_Corruption = 0;
        int SKIP_NextValidLink_CurrentLink_greater_1=0; //NextValidLink - CurrentLink > 1 : 이런 경우 문제가 생기는 듯....
        int SKIP_Path_Lenth_less_3 = 0;
        int SKIP_CurrentLink_NotContains_Path = 0;
        int SKIP_NextValidLink_NotContains_Path = 0;
        int SKIP_Replace_NotChange = 0;
        int ERROR_Replace_Error = 0;
        int SKIP_Replace_FAILURE = 0;
        int SKIP_INF=0;
        int SKIP_D_2=0;// CurrentLink가 목적지(D)로부터 -1번째 인 것, 목적지 바로 이전 link가 CurrentLink인 것, 재할당 대상 아님. 
        int SKIP_D_D=0;// CurrentLink가 목적지(D), 재할당 대상 아님. 
    };

    struct od_raw_info
    {
        string o_zone;
        string d_zone;
        // float walk_byc;
        // float pass_car;
        // float bus;
        // float train;
        // float taxi;
        // float etc;
        // float pass_taxi;
        // float etc_sum;
        float sum;
    };
    struct od_matrix_info
    {
        string o_taz;
        string d_taz;
        float total;
        // float weight;
    };
    struct od_matrix_event_info
    {
        string o_taz;
        string d_taz;
        float total;
        string begintime_str;
        string endtime_str;
        int begintime;
        int endtime;
        int duration;
    };
    struct vds2stdlink_info
    {
        string vds_id; //
        string link_id;
        string edge_id; //
        string taz;     //
        string std_link_id;
        string city_cd;
        string facility_type;
    };
    struct simulation_info
    {
        int intervalbegin;
        int intervalend;
        string roadID;
        int VehPassed;
        float AverageSpeed;
        float AverageDensity;
        float WaitingQLength;
        float WaitingTime;
        int SumTravelLength;
        int SumTravelTime;
    };
    struct tazboundary_info
    {
        string taz;
        string gu_name;
        string dir;
    };
    struct othertaz_info
    {
        string taz;
        string dj_dir;
        string dj_ysg_dir;
        string dj_sg_dir;
        string dj_jg_dir;
        string dj_dg_dir;
        string dj_ddg_dir;
        string dj_sample_dir;
        string sj_dir;
        string sj_sample_dir;
        string dj_dunsan_dir;
        string dj_dunsan_grid_dir;
        string dj_doan_dir;
        string dj_cdd1_dir;
        string dj_cdd2_dir;
        string dj_cdd3_dir;
        string dj_vissim_dir;
        string ic_check;
    };
    struct spot_info
    {
        string edgeid;
        string edge_taz;
        string edge_matching;
        string edge_date;
        string edge_fprefix;
        string spot_name;
        string spot_dir;
        string spot_date;
        string spot_fprefix;
        string spot_dir_dist;
        string spot_vw;
    };
    struct vds_raw_info
    {
        string VDS_ID;
        // string EDGE_ID;
        // string TAZ;

        string YMD_ID; //*-->등록시각
        string HH_ID;  //*-->등록시각
        // string MN_ID; //*-->등록시각
        // string DAY_CLS; //*-->요일구분
        // string LINK_ID; //*vds2stdlink_dj (std_link_id)
        // string ROAD_ROUTE_ID;
        //  string ROUTE_DIR;
        //  string WTHR_GRP_CD;

        // string RSE_LINK_TRVL_SPD;
        // string RSE_TRVL_TM;
        // string RSE_COLCT_CAR_CNT;
        // string SECTN_TRVL_SPD_5MN;
        // string SECTN_TRVL_TM_5M;
        // string SECTN_TRVL_SPD_15MN;
        // string SECTN_TRVL_TM_15M;
        // string SECTN_TRVL_SPD_YMDH;
        // string SECTN_TRVL_TM_YMDH;
        // string SECTN_CAR_CNT;
        // string SECTN_CNGTN_GRD;
        // string SECTN_COLCT_TYPE_CLS;
        // string PTRN_TRVL_SPD_5MN;
        // string PTRN_TRVL_SPD_15MN;
        // string PTRN_TRVL_SPD_YMDH;

        // string VDS_TR_VOL_5MN;       //*-->교통량int
        // string VDS_SM_TR_VOL_5MN;    //*-->소형교통량int
        // string VDS_MD_TR_VOL_5MN;    //*-->중형교통량int
        // string VDS_LG_TR_VOL_5MN;    //*-->대형교통량int
        // //string VDS_TRVL_SPD_5MN;   //*-->통행속도float
        // //string VDS_TRVL_TM_5MN;
        // //string VDS_OCCUPY_RATE_5MN;        //*-->점유율float
        // //string VDS_AVG_CAR_LEN_5MN;        //*-->평균차량길이float
        // //string VDS_AVG_CAR_TM_5MN; //*-->평균차량시간float

        // string VDS_TR_VOL_15MN;
        // string VDS_SM_TR_VOL_15MN;
        // string VDS_MD_TR_VOL_15MN;
        // string VDS_LG_TR_VOL_15MN;
        // string VDS_TRVL_SPD_15MN;
        // string VDS_TRVL_TM_15MN;
        // string VDS_OCCUPY_RATE_15MN;
        // string VDS_AVG_CAR_LEN_15MN;
        // string VDS_AVG_CAR_TM_15MN;

        string VDS_TR_VOL_YMDH;
        // string VDS_SM_TR_VOL_YMDH;
        // string VDS_MD_TR_VOL_YMDH;
        // string VDS_LG_TR_VOL_YMDH;
        // string VDS_TRVL_SPD_YMDH;
        // string VDS_TRVL_TM_YMDH;
        // string VDS_OCCUPY_RATE_YMDH;
        // string VDS_AVG_CAR_LEN_YMDH;
        // string VDS_AVG_CAR_TM_YMDH;

        // string SECTN_DELAY_TM;
        // string BASE_SPD_TM;
        // string DELAY_TM;
        // string FREEFLOW_SPD;
        // string FREEFLOW_TRVL_TM;
        // string TRVL_TM_95;
        // string TTI;
        // string PTI;
        // string BI;

        // string ETL_TYPE;//*-->
        // string ETL_DATE;//*-->
    };
    struct vds_weight_info
    {
        int time_int;
        string time_str;
        int count;
        double weight_sum;
        double weight_avg;
    };
    struct vds_volume_info
    {
        int time_int;
        string time_str;
        int count;
        double volume_sum;
        double volume_avg;
    };


    //------------------------ 2026

    struct avi_jj_info_t
    {
        //AVI_ID,AVI_SPOT_ID,LINK_ID_1,LINK_ID_2,INSTL_POS,LOT,LAT,INSTL_ADDR,AVI_SPOT_NM
        string AVI_ID;      // O key
        string AVI_SPOT_ID; // O key
        string LINK_ID;     // O value
        string LINK_ID_2;
        string INSTL_POS;
        double LOT;
        double LAT;
        string INSTL_ADDR;
        string AVI_SPOT_NM;

    };
    struct avi_jj_stat_1h_t
    {
        //STATS_DT,AVI_SPOT_ID,LANE_NO,PSNG_VEH_CNT,LPN_MISS_CNT
        string STATS_DT;    // O key
        string AVI_SPOT_ID; // O key
        int LANE_NO;        // O key
        int PSNG_VEH_CNT;   // O value
        int LPN_MISS_CNT;
    };

    struct avi_gg_info_t
    {
        //AVI_SXN_ID,AVI_SXN_NM,AVI_SXN_LEN,BGNG_AVI_SPOT_ID,END_AVI_SPOT_ID,LINK_ID
        string AVI_SXN_ID;      // O key
        string AVI_SXN_NM;
        int AVI_SXN_LEN;
        string BGNG_AVI_SPOT_ID;
        string END_AVI_SPOT_ID;
        string LINK_IDs;         // O value
        vector<string> LINK_IDv;
    };
    struct avi_gg_stat_1h_t
    {
        //STATS_DT,AVI_SXN_ID,SPD,TRAV_TIME,MATCH_DATA_CNT,NORM_DATA_CNT
        string STATS_DT;    // O key
        string AVI_SXN_ID;  // O key
        double SPD;         // O value
        int TRAV_TIME;
        int MATCH_DATA_CNT;
        int NORM_DATA_CNT;
    };


    struct rse_jj_info_t
    {
        //RSE_ID,NODE_ID,LINK_ID,INSTL_POS,LOT,LAT,INSTL_ADDR
        string RSE_ID;  // O key
        string NODE_ID; // O key
        string LINK_ID; // O value
        string INSTL_POS;
        double LOT;
        double LAT;
        string INSTL_ADDR;

    };
    struct rse_jj_stat_1h_t
    {
        //STATS_DT,RSE_ID,PSNG_VEH_CNT
        string STATS_DT;    // O key
        string RSE_ID;      // O key
        int PSNG_VEH_CNT;   // O value
    };

    struct rse_gg_info_t
    {
        //RSE_SXN_ID,RSE_SXN_NM,RSE_SXN_LEN,BGNG_RSE_ID,END_RSE_ID,LINK_ID
        string RSE_SXN_ID;  // O key
        string RSE_SXN_NM;
        int RSE_SXN_LEN;
        string BGNG_RSE_ID;
        string END_RSE_ID;
        string LINK_IDs;     // O value
        vector<string> LINK_IDv;
    };
    struct rse_gg_stat_1h_t
    {
        //STATS_DT,RSE_SXN_ID,SPD,TRAV_TIME,MATCH_DATA_CNT,NORM_DATA_CNT
        string STATS_DT;    // O key
        string RSE_SXN_ID;  // O key
        double SPD;         // O value
        int TRAV_TIME;
        int MATCH_DATA_CNT;
        int NORM_DATA_CNT;
    };

    struct its_jj1_info_t
    {
        string DTSPTP_CD;   // O key
        string SPOT_ID;     // O key
        int CARLN_NMBCNT;
        string LINK_ID;     // O value
    };

    struct its_jj1_stat_1h_t
    {
        string JJ1_YMDHMS;  // O key
        string JJ1_GUBUN;   // O key
        string JJ1_ID;      // O key
        int JJ1_LANE;       // O key
        int VOLUME;         // O value
        double SPEED;
        double OCCUPANCY;
        string BASE_YMD;
    };

    struct its_gg1_info_t
    {
        string GG1_ID;      // O key
        int GG1_COUNT;
        string NODE_FROMID;
        string NODE_TOID;
        string KNAME;
        int DISTANCE;
        string LINK_IDs;     // O value
        vector<string> LINK_IDv;     // O value

    };
    struct its_gg1_stat_vd_1h_t
    {
        string PRCSG_DAYHMINSEC;    // O key
        string SCTNLV1_ID;          // O key
        int TRFFCVLM;
        double VHCLE_KPH;           // O value
        double OCCPNCY;
        string STNDR_YRMTHDAT;
    };
    
    //------------------------ 2026


    class Router
    {
    private:
        // Calibration damping; each applies once to ADD and REMOVE.
        static constexpr double POINT_VOLUME_DAMPING = 0.50;
        static constexpr double SECTION_SPEED_DAMPING = 0.50;

    public:
        Router();
        virtual ~Router();

        SALT_ANA::Metrics runAnalyticalV0(const std::string& output_csv = "");

        // Explicit opt-in: ordinary MPDUA/TRIP never inherits calibration policy.
        void setCalibrationMode(bool enabled);
        bool isCalibrationMode() const { return calibration_mode; }

        int HHmmssToSeconds(const std::string& timeStr);
        int HHmmssDiffSeconds(const std::string& start, const std::string& end);
        int HHmmToSeconds(const std::string& timeStr);
        int HHmmDiffSeconds(const std::string& start, const std::string& end);
        static bool COMP_BY_TRIP_INFO_departtime(const trip_info &x, const trip_info &y);
        static bool cmp_departtime(const trip_info &a, const trip_info &b);
        static bool COMP_BY_OD_RAW_TARGET(const od_raw_info &x, const od_raw_info &y);
        static bool COMP_BY_VDS_RAW_TARGET(const vds_raw_info &x, const vds_raw_info &y);
        vector<string> split(string input, char dlim);
        std::string &ltrim(std::string &s);
        std::string &rtrim(std::string &s);
        std::string &trim(std::string &s);
        bool startsWith(const std::string str, const std::string prefix);
        bool endsWith(std::string const &fullString, std::string const &ending);
        bool fexists(std::string filename);
        vector<string> flist(string path);
        string time_now();
        bool contain_edge_id_in_via(string via, string edge_id);
        bool contain_edge_ids_in_via(string via, set<string> edge_ids);

        bool getConfig(string path);// 2025
        void log_file_write(string code, string desc, bool init, string path);


        void get_taz_target(string path, bool pr = false);
        void get_vds_target(string path, bool pr = false);
        void get_vds2stdlink(string path, bool pr = false);
        void get_vds2stdlink_spot(bool pr = false);
        void get_vds2stdlink_sj(string path, bool pr = false);
        void get_vds2stdlink_kjuj(string path, bool pr);//2026
        bool load_calibration_point_targets(string path, bool pr = false);//2026 KJUJ point map -> legacy in-memory VDS structures

        void get_zone2taz(string path, bool pr = false);
        bool chk_taz_target(string taz);
        void get_od_raw(string path_r, string path_w);
        void get_od_raw_target(string path_r);
        void make_od_matrix(string path_w);
        void get_od_matrix(string path);
        void get_vds_raw_dj(string path_r, string path_w);
        void get_vds_raw_sj(string vdsr_dir, string path_w);
        void get_vds_raw_kjuj(string vdsr_dir, string path_w); //2026

        bool build_ulsan_1h_raw_from_5min();
        bool preprocess_vds_raw_kjuj_from_calibration(); //2026 RAW calibration -> in-memory vds_raw_target

        void get_vds_raw_target(string path_r);
        void make_vds_table(string path_w);
        void make_vds_weight_day_avg(string day);
        void make_vds_volume_day(string day);
        string valid_vds_volume_day();
        map<int, vds_weight_info> make_cal_vds_weight_day_avg(map<string, vector<double>> _vds_weight_day);
        bool make_taz_edge(SimulationController *sc);
        bool make_vds_edge();
        void make_vds_od_taz_probability();
        vector<string> valid_vds_od_taz_probability();
        void make_time_based_od_matrix(string t_od_matrix_path);
        map<string, vector<int>> make_lack_vds_volume_day();

        
        std::vector<vector<pair<double, int>>> buildCostGraph(map<int, SALT::Link *> links, RouteSelect RT=MINTRVTIME);//2025
        void dijkstra_partial(const vector<vector<pair<double, int>>>& graph, int start, vector<double>& distances, vector<int>& previous);  
        void parallel_dijkstra_all_pairs(const vector<vector<pair<double, int>>>& graph, vector<vector<double>>& all_distances, vector<vector<int>>& all_previous);
        // 2026 LARGE NETWORK - LAZY ORIGIN ROUTING
        bool ensure_routing_origin(int start, RouteSelect RS=MINTRVTIME);
        void clear_routing_cache(RouteSelect RS=MINTRVTIME);
        // 2026 LARGE NETWORK - LAZY ORIGIN ROUTING
        vector<int> reconstruct_path(int start, int end, RouteSelect RS=MINTRVTIME);//2025

        int make_routing_table(std::vector<SALT::Link *> links, RouteSelect RS=MINTRVTIME);//2025
        string get_routing_path(string _from, string _to, RouteSelect RS=MINTRVTIME);//2025
        string get_routing_path_stopover(string from, string to, vector<string> stopover, RouteSelect RS=MINTRVTIME);//2025
        string getPassedRouteString(VehicleInterface* vid, string CurrentLinkID, RouteSelect RS=MINTRVTIME);// 2025
        void get_sim_result(string path);

        vector<int> distribution_random_int(const int nrolls, int min, int max, bool print_out); // range : [min, max];
        vector<double> distribution_uniform(const int nrolls, const double min, const double max, bool print_out);
        vector<int> distribution_uniform_int(const int nrolls, const double min, const double max, bool print_out);
        vector<double> distribution_uniform_real(const int nrolls, const int nstars, const int nintervals, const double min, const double max, bool print_out);
        vector<double> distribution_normal(const int nrolls, const int nstars, const double mean, const double std, bool print_out);
        vector<int> distribution_poisson(const int nrolls, const int nstars, const double mean, bool print_out);
        vector<double> distribution_exponential(const int nrolls, const double lamda, bool print_out);

        void write_file_route_xml(int currentStep, RouteSelect RS=MINTRVTIME); //2025
        void write_file_route_xml_completed(SALT::SimulationController *sc);//2025 
        void write_file_trips_csv(); //2025
        void read_file_trips_csv();//2025
        vector<trip_info> get_trips_info();
        vector<trip_info> get_routes_info(RouteSelect RS=MINTRVTIME);

        map<int, SALT::Link *> get_map_graph_to_link() {return this->mapGraphToLink;}
        void set_mapGraph(SALT::Link *_link, int pos) {mapGraph[_link] = pos;}
        void set_mapGraphToLink(int pos, SALT::Link *_link) {mapGraphToLink[pos] = _link;}
        void set_mapGraphID2IDX(string id, int pos) {mapGraphID2IDX[id] = pos;}
        void set_num_vertices(int _num_v) { num_vertices = _num_v; }


        void runSetUp(int argc, char **argv, SALT::SimulationController *sc);
        void runData(SimulationController *sc);
        void runDijkstra(SimulationController *sc);

        void runOD2Trips(SimulationController *sc);

        void read_file_time_based_od_matrix(string t_od_matrix_path);
        void runOD2Trips_NoVds();

        void read_file_taz_edges_event_csv(string path); //2025
        void read_file_od_matrix_event_csv(string path); //2025
        void read_file_trips_event_received(); //2025 //vector<trip_info> trips_info_event_received; // 2025 제공 생성방식
        void runOD2Trips_event();//2025 //vector<trip_info> trips_info_event;// 2025 --> 즉시 생성방식

        void prepareIndependentSimTrips(); // Renumber IDs; preserve explicit ADD VIA
        void runRouter(int currentStep);// 2025

        void runSimulator();
        float runCalibrator(); // LEGACY - keep for existing processes
        SALT_CAL::CalibrationMetrics runCalibration2026(SimulationController *sc); // 2026 integrated calibrator
        double GetRSquare(const std::vector<double>& actual, const std::vector<double>& predicted);

        void duaRouter(int currentStep, vector<VehicleInterface*> ChangeList, SALT::SimulationController *sc, RouteSelect RS=MINTRVTIME); // 2025

        void duaStatistics(SALT::SimulationController *sc, RouteSelect RS=MINTRVTIME); // 2025
        vector<VehicleInterface*> get_ChangeList(SALT::SimulationController *sc);// 2025
        void replaceCurrentRoutesWithPreference(vector<VehicleInterface*> ChangeList, SALT::SimulationController *sc); //2025
        void MPduaRouter(int currentStep, SALT::SimulationController *sc, bool write); //2025


        //------------------2026 BEGIN
        bool buildCalibrationFiles();

        void print_upstream_links(SimulationController *sc,const string& target_link_id,int max_hop,double max_distance = -1.0);
        void print_upstream_summary(SimulationController *sc,int max_hop);
        vector<injection_candidate_info> get_injection_candidates(SimulationController *sc,const string& target_link_id,int max_hop,double max_distance);
        int add_point_injection_hour(SimulationController *sc,int hour,map<string, vector<int> >& lack_vds_volume_day,vector<trip_info>& hour_trips,int max_hop,double max_distance,int calibration_stage = 1,const map<pair<string, int>, bool>* narrow_map = NULL);
        void build_point_residual_day();
        int remove_point_negative_residual();
        int add_point_positive_residual(SimulationController *sc);

        //test code
        int inject_point_add_test(SimulationController *sc,const string& facility_id,int hour,int add_count,int max_hop,double max_distance);
        bool test_point_residual_patch(SimulationController *sc);

        void load_calibration_section_link_map(string path);
        void load_section_real_day();
        bool build_section_sim_hour(SimulationController *sc, const string& section_key, int hour, section_sim_hour_info& result);
        void build_section_residual_day(SimulationController *sc);
        int inject_section_add(SimulationController *sc,const vector<trip_info>& base_trips,const string& section_key,int hour,int add_count,int max_hop,double max_distance,int calibration_stage,string& fail_type);
        int add_section_positive_residual(SimulationController *sc);
        int remove_section_negative_residual(SimulationController *sc);

        //test code
        bool test_section_aggregation_fake(SimulationController *sc);
        void test_section_runtime_actual(SimulationController *sc);
        int inject_section_add_test(SimulationController *sc,const string& section_key,int hour,int add_count,int max_hop,double max_distance);

        bool valid_calibration_day_target();

        void print_calibration_data_summary();
        
        void printMemoryUsage(const string& tag);
        //------------------2026 END


        void update_routing_table(SimulationController *sc, SALT::RouteSelect rs);

        config_info get_routing_config() { return routing_config; }
        void set_global_path(string path) { Global_Path = path; }

        //--------------> GLOBAL VRIABLES
        const int INF = INT_MAX; //2147483647
        const int RESTRICT_VALUE =  999999999;
        RouteSelect DEFAULT_RS = MINTRVTIME;

        string Global_Path;

        ofstream log_file;

        //SimulationController *SC;
        config_info routing_config;

        map<RouteSelect, vector<trip_info>> MAP_trips_info;// 2025
        vector<trip_info> trips_info;// 2025
        vector<trip_info> trips_info_event;// 2025 --> 즉시 생성방식
        vector<trip_info> trips_info_event_received; // 2025 제공 생성방식

        map<RouteSelect, vector<dua_statistics_info>> dua_statistics;
        string day_target;
        vector<string> hour_target;
        vector<string> taz_target;
        vector<string> vds_target;
        map<string, string> zone2taz;                      // key zone
        map<string, string> taz2zone;                      // key taz
        map<string, vds2stdlink_info> vds2stdlink_vds_id;  // key vds_id
        map<string, vds2stdlink_info> vds2stdlink_edge_id; // key edge_id
        map<string, vds2stdlink_info> vds2stdlink_link_id; // key vds_link_id

        map<string, vds2stdlink_info> vds2stdlink_spot_vds_id;  // key vds_id
        map<string, vds2stdlink_info> vds2stdlink_spot_edge_id; // key edge_id
        map<string, vds2stdlink_info> vds2stdlink_spot_link_id; // key vds_link_id

        vector<od_raw_info> od_raw;
        vector<vds_raw_info> vds_raw;
        vector<od_raw_info> od_raw_target;
        vector<vds_raw_info> vds_raw_target;

        vector<od_matrix_info> od_matrix;
        map<string, map<string, map<int, int>>> vds_table; // key VDS_ID --> YMD_ID --> HH_ID --> VDS_TR_VOL_YMDH

        vector<od_matrix_event_info> od_matrix_event;// 2025
        map<string, vector<string>> taz_edge_event; // key taz

        map<string, vector<string>> taz_edge; // key taz
        map<string, vector<string>> taz_edge_o;
        map<string, vector<string>> taz_edge_d;
        map<string, vds2stdlink_info> vds_edge_vds_id;  // key vds_id
        map<string, vds2stdlink_info> vds_edge_edge_id; // key edge_id
        // map<pair<string, string>, vds2stdlink_info*> vds_edge; //key vds_id, edge_id

        map<int, vds_weight_info> vds_weights_day_avg; // key time(string) 01:00:00 --> time(int) 1 ---> ***** OD(O) *****
        map<string, vector<int>> vds_volume_day;       // key vds_id ---> ***** CAL(O) *****

        map<int, vector<od_matrix_info>> time_based_od_matrix; // key time 0~24

        // ROUTING TABLE
        int num_vertices;
        map<SALT::Link *, int> mapGraph;
        map<int, SALT::Link *> mapGraphToLink;
        map<string, int> mapGraphID2IDX;

        map<RouteSelect, std::vector<std::vector<double>>> RT_DIST;// 2025
        map<RouteSelect, std::vector<std::vector<int>>> RT_NEXT;// 2025

        // 2026 LARGE NETWORK - LAZY ORIGIN ROUTING
        map<RouteSelect, std::vector<std::vector<pair<double, int>>>> RT_GRAPH;
        map<RouteSelect, std::list<int>> RT_CACHE_LRU;
        map<RouteSelect, std::unordered_map<int, std::list<int>::iterator>> RT_CACHE_POS;
        map<RouteSelect, std::unordered_set<int>> RT_ORIGIN_SEEN;

        map<RouteSelect, long long> RT_CACHE_HIT;
        map<RouteSelect, long long> RT_CACHE_MISS;

        size_t ROUTING_ORIGIN_CACHE_MAX = 20000;
        // 2026 LARGE NETWORK - LAZY ORIGIN ROUTING
        void setRoutingOriginCacheMax(size_t value)
        {
            ROUTING_ORIGIN_CACHE_MAX = value;
        }

        map<pair<string, string>, map<string, float>> od_taz_vds_probability; //; //od_taz, vds, count
        map<string, map<pair<string, string>, float>> vds_od_taz_probability; //; //vds, od_taz, count

        vector<simulation_info> simulation_result;

        vector<map<string, vector<double>>> vds_sim_volume_rate_vector;
        vector<map<string, vector<double>>> sim_vds_volume_rate_vector;
        vector<map<string, vector<int>>> sim_result_VehPassed_vector;
        vector<map<string, vector<int>>> vds_volume_day_vector;
        vector<map<string, vector<int>>> vds_sim_volume_count_vector;
        vector<map<string, vector<double>>> sim_sum_mape_vector;


        //------------------2026 BEGIN
        map<string, vector<point_residual_info> > point_residual_day;
        map<string, vector<calibration_section_link_info> > calibration_section_links;
        map<string, vector<section_real_hour_info> > section_real_day;
        map<string,vector<SALT_CAL::SectionCalibrationResult> > section_residual_day;

        SALT_CAL::CalibrationRuntime calibration_runtime;
        //------------------2026 END

    private:
        // Eligible FROM/TO links (length >= scenario parameter.minCellLength).
        // Rebuilt from the current network before Calibration input preparation.
        bool calibration_mode = false;
        bool trip_endpoints_initialized = false;
        std::unordered_set<std::string> valid_trip_endpoint_links;
        void initialize_trip_endpoints(SimulationController* sc);
        bool is_valid_trip_endpoint(const std::string& link_id) const;
        void validate_trip_endpoints_or_exit(const char* context) const;

    };
}

#endif // SALT_ROUTING_H
