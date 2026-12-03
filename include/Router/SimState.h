#pragma once
#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace SALT_CAL {
struct SimStateBin {
    std::string city_cd, section_id;
    double veh_from=0,veh_to=0,avg_veh_cnt=0,avg_spd=0;
    int data_cnt=0;
    double std_spd=0;
    int point_cnt=0;
    double local_slope=0,local_r2=0,spd_per_100_veh=0;
    double min_spd=0,max_spd=0,spd_position=0;
    std::string traffic_state;
};

class SimState {
public:
    struct Config {
        std::string dataRoot; // e.g. ../data/2026KJWJTDG

        bool simAllowMissingMidLinks=true;
        int localRange=100;
        int minPointCount=3;
        double sensitiveSpdPer100=0.20;
        double localRSquareMin=0.50;
        double freeFlowPosition=0.67;
        double saturatedPosition=0.33;
    };
    explicit SimState(const Config& config);
    bool BuildSimStates();
    bool LoadSimState(int bin_size, std::string* error=nullptr);
    bool FindNearestSimStateBin(int bin_size, const std::string& section_key, double sim_q, SimStateBin& out) const;
    std::size_t GetSimStateBinCount(int bin_size) const;
    // Conveniently load all 3 generated CSV files.
    bool LoadAll(std::string* error=nullptr);
private:
    Config cfg_;
    std::map<int,std::map<std::string,std::vector<SimStateBin>>> sim_state_bins_;
    std::string StatePath(int bin_size) const;
};
} // namespace SALT_CAL
