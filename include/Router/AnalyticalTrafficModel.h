#ifndef SALT_ANALYTICAL_TRAFFIC_MODEL_H
#define SALT_ANALYTICAL_TRAFFIC_MODEL_H

#include <map>
#include <string>
#include <vector>

namespace SALT_ANA
{
    struct Trip
    {
        int id = -1;
        double depart = 0.0;
        std::string route;
    };

    struct SectionLink
    {
        std::string section_key;
        int seq = 0;
        std::string link_id;
    };

    struct RealSpeed
    {
        std::string section_key;
        int hour = -1;
        double speed = 0.0;
        bool valid = false;
    };

    struct SectionHourResult
    {
        std::string section_key;
        int hour = -1;
        double ana_q = 0.0;
        double ana_speed = 0.0;
        double section_length_m = 0.0;
        double section_tt_sec = 0.0;
        double real_speed = 0.0;
        double ape = 0.0;
        bool real_valid = false;
        bool valid = false;
        std::string invalid_reason;
    };

    struct Metrics
    {
        int valid_count = 0;
        double mape = 0.0;
        double r_square = 0.0;
        bool has_mape = false;
        bool has_r_square = false;
    };

    struct Config
    {
        // V0 deliberately keeps only a few transparent parameters.
        double saturation_flow_per_lane_vph = 1800.0;
        double unsignalized_capacity_per_lane_vph = 1900.0;
        double bpr_alpha = 0.15;
        double bpr_beta = 4.0;
        double max_link_tt_multiplier = 20.0;
        double min_effective_green_ratio = 0.05;
        double max_queue_delay_sec = 3600.0;
    };

    class AnalyticalTrafficModel
    {
    public:
        bool LoadNetwork(const std::string& node_file,
                         const std::string& edge_file,
                         const std::string& connection_file,
                         const std::string& tss_file,
                         std::string* error = 0);

        bool Evaluate(const std::vector<Trip>& trips,
                      const std::vector<SectionLink>& section_links,
                      const std::vector<RealSpeed>& real_speeds,
                      std::vector<SectionHourResult>& out_results,
                      Metrics& out_metrics,
                      std::string* error = 0);

        bool WriteCsv(const std::string& path,
                      const std::vector<SectionHourResult>& results,
                      std::string* error = 0) const;

        void SetConfig(const Config& cfg) { config_ = cfg; }
        const Config& GetConfig() const { return config_; }

        size_t GetEdgeCount() const { return edges_.size(); }
        size_t GetConnectionCount() const { return connections_.size(); }
        size_t GetSignalCount() const { return signals_.size(); }

    private:
        struct Edge
        {
            std::string id;
            std::string from;
            std::string to;
            int lanes = 1;
            double speed_kph = 30.0;
            double length_m = 0.0;
        };

        struct Connection
        {
            std::string from_edge;
            std::string to_edge;
            int from_lane = -1;
            int to_lane = -1;
            std::string tl;
            int link_index = -1;
            bool uncontrolled = false;
        };

        struct Phase
        {
            std::string state;
            double duration = 0.0;
        };

        struct Schedule
        {
            std::string id;
            double offset = 0.0;
            std::vector<Phase> phases;
        };

        struct Plan
        {
            int start_time = 0;
            std::string schedule_id;
            double offset = 0.0;
        };

        struct Signal
        {
            std::string node_id;
            std::string default_plan;
            std::map<std::string, Schedule> schedules;
            std::vector<Plan> plans;
        };

        struct HourFlow
        {
            double link_q[24] = {0};
        };

        struct MovementKey
        {
            std::string from;
            std::string to;
            bool operator<(const MovementKey& rhs) const
            {
                if (from != rhs.from) return from < rhs.from;
                return to < rhs.to;
            }
        };

        struct MovementFlow
        {
            double q[24] = {0};
        };

        struct MovementPerformance
        {
            double delay_sec[24] = {0};
            double capacity_vph[24] = {0};
            double queue_veh[24] = {0};
        };

        Config config_;
        std::map<std::string, Edge> edges_;
        std::vector<Connection> connections_;
        std::map<MovementKey, std::vector<size_t> > movement_connections_;
        std::map<std::string, Signal> signals_;

        static std::vector<std::string> SplitRoute(const std::string& route);
        static std::string CsvEscape(const std::string& s);
        static double Clamp(double x, double lo, double hi);

        const Schedule* ActiveSchedule(const Signal& signal, int second_of_day) const;
        double GreenRatio(const Connection& c, int second_of_day) const;
        double MovementCapacity(const MovementKey& key,
                                int hour,
                                double green_ratio) const;
        double UniformSignalDelay(double cycle_sec,
                                  double green_ratio,
                                  double degree_of_saturation) const;
        double GetCycleSec(const Connection& c, int second_of_day) const;

        void BuildFlows(const std::vector<Trip>& trips,
                        std::map<std::string, HourFlow>& link_flows,
                        std::map<MovementKey, MovementFlow>& movement_flows) const;

        void BuildMovementPerformance(
            const std::map<MovementKey, MovementFlow>& movement_flows,
            std::map<MovementKey, MovementPerformance>& perf) const;

        double LinkTravelTimeSec(
            const std::string& link_id,
            int hour,
            const std::map<std::string, HourFlow>& link_flows,
            const std::map<MovementKey, MovementFlow>& movement_flows,
            const std::map<MovementKey, MovementPerformance>& movement_perf) const;

        static Metrics CalculateMetrics(const std::vector<SectionHourResult>& results);
    };
}

#endif
