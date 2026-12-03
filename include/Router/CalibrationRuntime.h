#ifndef CALIBRATION_RUNTIME_H
#define CALIBRATION_RUNTIME_H

#include <map>
#include <string>
#include <vector>

namespace SALT_CAL {

struct CalibrationThresholds
{
    double mape_max;
    double rsquare_min;

    CalibrationThresholds()
        : mape_max(0.10), rsquare_min(0.95) {}
};

struct CalibrationMetrics
{
    int valid_count;
    double mape;
    double rsquare;
    bool has_mape;
    bool has_rsquare;
    bool pass_mape;
    bool pass_rsquare;
    bool pass;

    CalibrationMetrics()
        : valid_count(0), mape(0.0), rsquare(0.0),
          has_mape(false), has_rsquare(false),
          pass_mape(false), pass_rsquare(false), pass(false) {}
};

struct PointCalibrationInput
{
    std::string point_id;
    int hour;
    double real_q;
    double sim_q;

    PointCalibrationInput()
        : hour(-1), real_q(0.0), sim_q(0.0) {}
};

struct PointCalibrationResult
{
    std::string point_id;
    int hour;
    double real_q;
    double sim_q;
    double delta_q;

    PointCalibrationResult()
        : hour(-1), real_q(0.0), sim_q(0.0), delta_q(0.0) {}
};

struct SectionStateBin
{
    std::string city_cd;
    std::string section_id;
    double veh_from;
    double veh_to;
    double avg_veh_cnt;
    double avg_spd;
    int data_cnt;
    double std_spd;
    int point_cnt;
    double local_slope;
    double local_r2;
    double spd_per_100_veh;
    double min_spd;
    double max_spd;
    double spd_position;
    std::string traffic_state;

    SectionStateBin()
        : veh_from(0.0), veh_to(0.0), avg_veh_cnt(0.0), avg_spd(0.0),
          data_cnt(0), std_spd(0.0), point_cnt(0), local_slope(0.0),
          local_r2(0.0), spd_per_100_veh(0.0), min_spd(0.0),
          max_spd(0.0), spd_position(0.0) {}
};

struct SectionCalibrationInput
{
    std::string section_id;
    int hour;
    double real_spd;
    double sim_spd;
    double sim_q;
    double density;
    double queue;

    SectionCalibrationInput()
        : hour(-1), real_spd(0.0), sim_spd(0.0), sim_q(0.0), density(0.0), queue(0.0) {}
};

struct SectionCalibrationResult
{
    std::string section_id;
    int hour;
    double real_spd;
    double sim_spd;
    double sim_q;
    double speed_error;
    double delta_q;

    bool has_state_bin;
    bool adjustable;
    std::string traffic_state;
    double selected_veh_from;
    double selected_veh_to;
    double selected_avg_veh_cnt;
    double local_slope;
    double local_r2;

    SectionCalibrationResult()
        : hour(-1), real_spd(0.0), sim_spd(0.0), sim_q(0.0),
          speed_error(0.0), delta_q(0.0), has_state_bin(false),
          adjustable(false), selected_veh_from(0.0), selected_veh_to(0.0),
          selected_avg_veh_cnt(0.0), local_slope(0.0), local_r2(0.0) {}
};

class CalibrationRuntime
{
public:
    CalibrationRuntime();

    void SetThresholds(double mape_max, double rsquare_min);
    void SetSimStateBestEffort(bool enabled);
    const CalibrationThresholds& GetThresholds() const;

    bool LoadMDState(const std::string& state_csv, const std::string& refs_csv, std::string* error_message = 0);
    bool IsMDState() const { return md_enabled_; }
    bool LoadState50(const std::string& csv_path, std::string* error_message = 0);
    std::size_t GetStateSectionCount() const;
    std::size_t GetStateBinCount() const;

    bool FindMDStateBin(const std::string& section_key, double q, double density, double queue, SectionStateBin& out) const;
    bool FindNearestStateBin(
        const std::string& section_key,
        double sim_q,
        SectionStateBin& out_bin) const;


    PointCalibrationResult EvaluatePoint(const PointCalibrationInput& input) const;
    SectionCalibrationResult EvaluateSection(const SectionCalibrationInput& input) const;

    CalibrationMetrics EvaluatePointMetrics(const std::vector<PointCalibrationResult>& results) const;
    CalibrationMetrics EvaluateSectionMetrics(const std::vector<SectionCalibrationResult>& results) const;

    static CalibrationMetrics ComputeMetrics(const std::vector<double>& actual,
                                             const std::vector<double>& predicted,
                                             const CalibrationThresholds& thresholds);

private:
    CalibrationThresholds thresholds_;
    struct MDBin { SectionStateBin value; double qbin, dbin, wbin; };
    struct MDRef { double density_p95, queue_p95; };
    bool md_enabled_ = false;
    std::map<std::string, std::vector<MDBin> > md_bins_;
    std::map<std::string, MDRef> md_refs_;
    bool sim_state_best_effort_;
    std::map<std::string, std::vector<SectionStateBin> > state_bins_;
};

} // namespace SALT_CAL

#endif
