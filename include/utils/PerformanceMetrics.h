#ifndef SALT_PERFORMANCE_METRICS_H
#define SALT_PERFORMANCE_METRICS_H

#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <iomanip>
#include <limits>

namespace SALT {
namespace performance {
// One process-local aggregate shared by the core and libsalt translation units.
// Single-threaded libsalt lifecycle only; no locks or per-object history.
enum Metric {
    ROUTER_CONFIG, ROUTER_PREPROCESS, INITIAL_TABLE, TRIP_PREPARATION,
    INITIAL_ALLOCATION, DYNAMIC_LOAD, BEFORE_SYNC, AFTER_SYNC, EVENT,
    DEPARTURE_INSERTION, CELL_PREPROCESS, CELL_PROCESS_SEND, CELL_POSTPROCESS,
    VIRTUAL_TRANSIT, SIGNAL_UPDATE, PERIODIC_OUTPUT, TRAJECTORY_OUTPUT,
    ACTIVE_REFRESH, PROGRESS, REBUILD, ALLOCATION, ROUTE_EXPORT, METRIC_COUNT
};

enum WorkCounter {
    WC_CELL_PREPROCESS_CALLS,
    WC_CELL_PROCESS_CALLS,
    WC_CELL_POSTPROCESS_CALLS,
    WC_VALID_CELLS_CONSIDERED_PREPROCESS,
    WC_VALID_CELLS_CONSIDERED_PROCESS,
    WC_VALID_CELLS_CONSIDERED_POSTPROCESS,
    WC_ACTIVE_CELLS_PROCESSED_PREPROCESS,
    WC_ACTIVE_CELLS_PROCESSED_PROCESS,
    WC_ACTIVE_CELLS_PROCESSED_POSTPROCESS,
    WC_ACTIVE_CELL_COUNT_SUM,
    WC_ACTIVE_CELL_COUNT_SAMPLES,
    WC_ACTIVE_CELL_COUNT_MAX,
    WC_VALID_CELL_COUNT_SAMPLE_SUM,
    WC_RUNNINGQ_PROCESS_CALLS,
    WC_RUNNINGQ_ITEMS_VISITED,
    WC_RUNNINGQ_MAX_SIZE_OBSERVED,
    WC_RUNNINGQ_REBUILD_ITEMS,
    WC_WAITINGQ_PROCESS_CALLS,
    WC_WAITINGQ_SORT_CALLS,
    WC_WAITINGQ_SORT_ITEMS_TOTAL,
    WC_WAITINGQ_SORT_SIZE_MAX,
    WC_WAITINGQ_ITEMS_VISITED,
    WC_WAITINGQ_MAX_SIZE_OBSERVED,
    WC_WAITINGQ_LENGTH_SCAN_ITEMS,
    WC_WAITINGQ_CONDITION_SCAN_ITEMS,
    WC_WAITINGQ_TAIL_COPY_ITEMS,
    WC_WAITINGQ_REBUILD_ITEMS,
    WC_RECEIVINGQ_PROCESS_CALLS,
    WC_RECEIVINGQ_SORT_CALLS,
    WC_RECEIVINGQ_SORT_ITEMS_TOTAL,
    WC_RECEIVINGQ_SORT_SIZE_MAX,
    WC_RECEIVINGQ_ITEMS_VISITED,
    WC_RECEIVINGQ_MAX_SIZE_OBSERVED,
    WC_RECEIVINGQ_CONDITION_SCAN_ITEMS,
    WC_RECEIVINGQ_ROLLBACK_ITEMS_VISITED,
    WC_SEND_ATTEMPT_COUNT,
    WC_RECEIVE_SUCCESS_COUNT,
    WC_RECEIVE_REJECT_COUNT,
    WC_CAPACITY_REJECT_COUNT,
    WC_RESTRICTED_ENTRY_REJECT_COUNT,
    WC_OTHER_RECEIVE_REJECT_COUNT,
    WC_CAPACITY_PASS_RATE_HEAD_REJECT_COUNT,
    WC_CAPACITY_ROOM_HEAD_REJECT_COUNT,
    WC_RESTRICTED_AND_CAPACITY_HEAD_REJECT_COUNT,
    WC_ROLLBACK_COUNT,
    WC_UNCHECKED_TAIL_ROLLBACK_COUNT,
    WC_PENDINGQ_PROCESS_CALLS,
    WC_PENDINGQ_ITEMS_VISITED,
    WC_PENDINGQ_MAX_SIZE_OBSERVED,
    WC_PENDINGQ_DEPART_SUCCESS_COUNT,
    WC_SIGNAL_CACHE_READ_CALLS,
    WC_SIGNAL_CACHE_MISS_COUNT,
    WC_SIGNAL_CACHE_READ_COPY_ITEMS,
    WORK_COUNTER_COUNT
};


enum RunningQTimer { RQ_TOTAL, RQ_CLASSIFICATION, RQ_MOVE, RQ_POP, RQ_TIMER_COUNT };

// Observation-only, process-local, single-thread aggregate. No Vehicle pointers.
struct RunningQStats {
    typedef unsigned long long Count;
    typedef std::chrono::steady_clock Clock;
    bool requested = false, enabled = false, configurationValid = true;
    bool overflow = false;
    Count begin = 0, end = 0, stride = 1024;
    Count callsSeen = 0, windowCalls = 0, sampledCalls = 0;
    Count completedCalls = 0, sampledCompleted = 0;
    Count incompleteCalls = 0, sampledIncomplete = 0;
    Count emptyCalls = 0, nonemptyCalls = 0, classifiedCalls = 0;
    Count examined = 0, stay = 0, move = 0, pop = 0;
    Count swaps = 0, moveCallbacks = 0, popCallbacks = 0;
    Count moveGroupsCompleted = 0, popGroupsCompleted = 0;
    Count invalidCompleted = 0, negativeResiduals = 0;
    std::array<double, RQ_TIMER_COUNT> seconds{};
    std::array<Count, RQ_TIMER_COUNT> timerCalls{};

    static bool decimal(const char* text, Count& value) {
        if (!text || !*text) return false;
        value = 0;
        for (const char* p = text; *p; ++p) {
            if (*p < '0' || *p > '9') return false;
            const Count digit = Count(*p - '0');
            if (value > (std::numeric_limits<Count>::max() - digit) / 10)
                return false;
            value = value * 10 + digit;
        }
        return true;
    }
    void add(Count& counter, Count value = 1) noexcept {
        if (value > std::numeric_limits<Count>::max() - counter) {
            counter = std::numeric_limits<Count>::max();
            overflow = true;
        } else counter += value;
    }
    void configure() {
        const char* flag = std::getenv("SALT_RUNNINGQ_OBSERVE");
        requested = flag && std::strcmp(flag, "0") != 0;
        if (!requested) return;
        const char* sampling = std::getenv("SALT_RUNNINGQ_STRIDE");
        configurationValid = std::strcmp(flag, "1") == 0 &&
            decimal(std::getenv("SALT_RUNNINGQ_BEGIN"), begin) &&
            decimal(std::getenv("SALT_RUNNINGQ_END"), end) &&
            begin < end && end <= Count(std::numeric_limits<int>::max()) &&
            (!sampling || decimal(sampling, stride)) && stride != 0;
        enabled = configurationValid;
        if (!configurationValid)
            std::cerr << "[RunningQObservationConfigError] invalid flag/window/stride; measurement disabled\n";
    }
    void writeSummary() const {
        if (!requested) return;
        std::cout << "[RunningQObservationSummary]\n"
                  << "configuration_valid=" << configurationValid << '\n'
                  << "observation_enabled=" << enabled << '\n'
                  << "thread_support=single_thread_only\n"
                  << "step_window_begin_inclusive=" << begin << '\n'
                  << "step_window_end_exclusive=" << end << '\n'
                  << "sample_stride=" << stride << '\n'
                  << "selection=window_call_ordinal_mod_stride_equals_zero\n"
                  << "timing_population=normal_complete_matched_samples_only\n"
                  << "classification_scope=mixed_classification_not_pure_container\n"
                  << "restore_scope=total_residual_not_separately_timed\n"
                  << "tryvehmove_calls_seen=" << callsSeen << '\n'
                  << "window_calls=" << windowCalls << '\n'
                  << "sampled_calls=" << sampledCalls << '\n'
                  << "completed_calls=" << completedCalls << '\n'
                  << "sampled_completed_calls=" << sampledCompleted << '\n'
                  << "incomplete_calls=" << incompleteCalls << '\n'
                  << "sampled_incomplete_calls=" << sampledIncomplete << '\n'
                  << "empty_calls=" << emptyCalls << '\n'
                  << "nonempty_calls=" << nonemptyCalls << '\n'
                  << "classified_calls=" << classifiedCalls << '\n'
                  << "entries_examined_completed_calls=" << examined << '\n'
                  << "stay_completed_calls=" << stay << '\n'
                  << "move_completed_calls=" << move << '\n'
                  << "pop_completed_calls=" << pop << '\n'
                  << "swap_calls=" << swaps << '\n'
                  << "move_callbacks_completed_groups=" << moveCallbacks << '\n'
                  << "pop_callbacks_completed_groups=" << popCallbacks << '\n'
                  << "move_groups_completed=" << moveGroupsCompleted << '\n'
                  << "pop_groups_completed=" << popGroupsCompleted << '\n'
                  << "invalid_completed_calls=" << invalidCompleted << '\n'
                  << "counter_overflow=" << overflow << '\n'
                  << "negative_sample_residuals=" << negativeResiduals << '\n'
                  << "coverage_available=" << (windowCalls != 0) << '\n'
                  << "sample_coverage=" << (windowCalls ? double(sampledCalls) / windowCalls : 0.0) << '\n';
        const char* names[RQ_TIMER_COUNT] = {
            "tryVehMove_total", "runningq_classification",
            "runningq_move_callbacks", "runningq_pop_callbacks"
        };
        for (int i = 0; i < RQ_TIMER_COUNT; ++i)
            std::cout << names[i] << "_sec=" << seconds[i] << '\n'
                      << names[i] << "_samples=" << timerCalls[i] << '\n';
        std::cout << "other_restore_bookkeeping_residual_sec="
                  << seconds[RQ_TOTAL] - seconds[RQ_CLASSIFICATION] -
                     seconds[RQ_MOVE] - seconds[RQ_POP] << '\n';
        const Count max = std::numeric_limits<Count>::max();
        const bool estimates = !overflow && move <= max - pop &&
            examined <= max - (move + pop) &&
            examined + move + pop <= max / 2;
        std::cout << "source_estimates_available=" << estimates << '\n';
        if (estimates)
            std::cout << "temporary_node_request_estimate=" << examined << '\n'
                      << "node_destroy_source_estimate=" << examined + move + pop << '\n'
                      << "tuple_copy_source_estimate=" << 2 * (examined + move + pop) << '\n';
        std::cout << "estimates_are_allocator_events=false\n"
                  << "[RunningQObservationSummaryEnd]\n";
    }
};

struct Metrics {
    typedef std::chrono::steady_clock Clock;
    RunningQStats runningq;
    bool enabled = false;
    bool session = false;
    bool loopOpen = false;
    bool explicitLoop = false;
    bool snapshotAvailable = false;
    std::array<double, METRIC_COUNT> seconds{};
    std::array<unsigned long long, METRIC_COUNT> calls{};
    Clock::time_point totalStart, initStart, loopStart;
    double initialization = 0.0, loop = 0.0;
    double initRoutingStart = 0.0;
    unsigned long long steps = 0;
    std::array<unsigned long long, WORK_COUNTER_COUNT> work{};
    // Snapshots of the existing VehicleManager counter, not a second counter.
    unsigned long long restrictedRollbackStart = 0, restrictedRollbackFinal = 0;
    bool restrictedRollbackSnapshotAvailable = false;
    bool validVectorTraversalObserved = false;
    std::size_t validCells = 0, activeCells = 0;
    std::size_t standby = 0, runningSet = 0, virtualTransit = 0;
    unsigned long long arrived = 0, terminated = 0;

    static double elapsed(Clock::time_point start, Clock::time_point end) {
        return std::chrono::duration<double>(end - start).count();
    }
    double routingSetup() const {
        return seconds[ROUTER_CONFIG] + seconds[ROUTER_PREPROCESS] +
               seconds[INITIAL_TABLE] + seconds[TRIP_PREPARATION] +
               seconds[INITIAL_ALLOCATION];
    }
    void beginSession() {
        *this = Metrics();
        const char* flag = std::getenv("SALT_PERFORMANCE");
        enabled = flag != nullptr && std::strcmp(flag, "1") == 0;
        if (!enabled) return;
        session = true;
        totalStart = initStart = Clock::now();
        initRoutingStart = routingSetup();
        runningq.configure();
    }
    void endInitialization() {
        if (!enabled || !session) return;
        // Only routing measured inside load is removed from load wall time.
        initialization = elapsed(initStart, Clock::now()) -
                         (routingSetup() - initRoutingStart);
    }
    void beginLoop(bool explicitBoundary) {
        if (!enabled || !session || loopOpen) return;
        explicitLoop = explicitBoundary;
        loopStart = Clock::now();
        loopOpen = true;
    }
    void endLoop() {
        if (!enabled || !loopOpen) return;
        loop += elapsed(loopStart, Clock::now());
        loopOpen = false;
    }
    void processedStep() {
        if (enabled && session) ++steps;
    }
    static double ratio(unsigned long long numerator, unsigned long long denominator) {
        return denominator ? double(numerator) / double(denominator) : 0.0;
    }
    void observeMax(WorkCounter counter, std::size_t size) {
        if (size > work[counter]) work[counter] = size;
    }
    void writeQueueSummary() const {
        const char* names[WORK_COUNTER_COUNT] = {
            "cell_preprocess_calls",
            "cell_process_calls",
            "cell_postprocess_calls",
            "valid_cells_considered_preprocess",
            "valid_cells_considered_process",
            "valid_cells_considered_postprocess",
            "active_cells_processed_preprocess",
            "active_cells_processed_process",
            "active_cells_processed_postprocess",
            "active_cell_count_sum",
            "active_cell_count_samples",
            "active_cell_count_max",
            "valid_cell_count_sample_sum",
            "runningq_process_calls",
            "runningq_items_visited",
            "runningq_max_size_observed",
            "runningq_rebuild_items",
            "waitingq_process_calls",
            "waitingq_sort_calls",
            "waitingq_sort_items_total",
            "waitingq_sort_size_max",
            "waitingq_items_visited",
            "waitingq_max_size_observed",
            "waitingq_length_scan_items",
            "waitingq_condition_scan_items",
            "waitingq_tail_copy_items",
            "waitingq_rebuild_items",
            "receivingq_process_calls",
            "receivingq_sort_calls",
            "receivingq_sort_items_total",
            "receivingq_sort_size_max",
            "receivingq_items_visited",
            "receivingq_max_size_observed",
            "receivingq_condition_scan_items",
            "receivingq_rollback_items_visited",
            "send_attempt_count",
            "receive_success_count",
            "receive_reject_count",
            "capacity_reject_count",
            "restricted_entry_reject_count",
            "other_receive_reject_count",
            "capacity_pass_rate_head_reject_count",
            "capacity_room_head_reject_count",
            "restricted_and_capacity_head_reject_count",
            "rollback_count",
            "unchecked_tail_rollback_count",
            "pendingq_process_calls",
            "pendingq_items_visited",
            "pendingq_max_size_observed",
            "pendingq_depart_success_count",
            "signal_cache_read_calls",
            "signal_cache_miss_count",
            "signal_cache_read_copy_items",
        };
        const unsigned long long restrictedRollbacks =
            restrictedRollbackFinal >= restrictedRollbackStart ?
            restrictedRollbackFinal - restrictedRollbackStart : 0;
        std::cout << "[P1BCellQueueSummary]\n"
                  << "queue_counter_scope=tryVehMove_tryVehSendSingle_tryVehReceive_tryVehDepart\n"
                  << "cell_traversal_mode=" << (work[WC_ACTIVE_CELL_COUNT_SAMPLES] ?
                      (validVectorTraversalObserved ? "valid_cell_vector" : "active_cell_set") : "not_observed") << '\n'
                  << "receive_rejections=direct_front_checks_restrict_priority\n"
                  << "queue_size_max_observation=function_entry_not_global_peak\n"
                  << "active_sample_point=after_departure_insertion_before_preprocess\n"
                  << "zero_denominator_ratio=0\n";
        for (int i = 0; i < WORK_COUNTER_COUNT; ++i)
            std::cout << names[i] << '=' << work[i] << '\n';
        std::cout << "restricted_entry_rollback_snapshot_available=" << restrictedRollbackSnapshotAvailable << '\n'
                  << "restricted_entry_rollback_count=" << restrictedRollbacks << '\n'
                  << "send_to_receive_success_ratio=" << ratio(work[WC_RECEIVE_SUCCESS_COUNT], work[WC_SEND_ATTEMPT_COUNT]) << '\n'
                  << "capacity_reject_per_send=" << ratio(work[WC_CAPACITY_REJECT_COUNT], work[WC_SEND_ATTEMPT_COUNT]) << '\n'
                  << "restricted_reject_per_send=" << ratio(work[WC_RESTRICTED_ENTRY_REJECT_COUNT], work[WC_SEND_ATTEMPT_COUNT]) << '\n'
                  << "rollback_per_send=" << ratio(work[WC_ROLLBACK_COUNT], work[WC_SEND_ATTEMPT_COUNT]) << '\n'
                  << "restricted_rollback_per_send=" << ratio(restrictedRollbacks, work[WC_SEND_ATTEMPT_COUNT]) << '\n'
                  << "waitingq_avg_sort_size=" << ratio(work[WC_WAITINGQ_SORT_ITEMS_TOTAL], work[WC_WAITINGQ_SORT_CALLS]) << '\n'
                  << "receivingq_avg_sort_size=" << ratio(work[WC_RECEIVINGQ_SORT_ITEMS_TOTAL], work[WC_RECEIVINGQ_SORT_CALLS]) << '\n'
                  << "runningq_items_per_step=" << ratio(work[WC_RUNNINGQ_ITEMS_VISITED], steps) << '\n'
                  << "waitingq_items_per_step=" << ratio(work[WC_WAITINGQ_ITEMS_VISITED], steps) << '\n'
                  << "receivingq_items_per_step=" << ratio(work[WC_RECEIVINGQ_ITEMS_VISITED], steps) << '\n'
                  << "avg_active_cell_count=" << ratio(work[WC_ACTIVE_CELL_COUNT_SUM], work[WC_ACTIVE_CELL_COUNT_SAMPLES]) << '\n'
                  << "avg_active_cell_ratio=" << ratio(work[WC_ACTIVE_CELL_COUNT_SUM], work[WC_VALID_CELL_COUNT_SAMPLE_SUM]) << '\n'
                  << "restricted_rollback_share_of_all_rollbacks=" << ratio(restrictedRollbacks, work[WC_ROLLBACK_COUNT]) << '\n'
                  << "signal_cache_hit_count=" << (work[WC_SIGNAL_CACHE_READ_CALLS] - work[WC_SIGNAL_CACHE_MISS_COUNT]) << '\n'
                  << "signal_cache_hit_ratio=" << ratio(work[WC_SIGNAL_CACHE_READ_CALLS] - work[WC_SIGNAL_CACHE_MISS_COUNT], work[WC_SIGNAL_CACHE_READ_CALLS]) << '\n'
                  << "signal_cache_miss_ratio=" << ratio(work[WC_SIGNAL_CACHE_MISS_COUNT], work[WC_SIGNAL_CACHE_READ_CALLS]) << '\n'
                  << "signal_cache_avg_copy_items_per_read=" << ratio(work[WC_SIGNAL_CACHE_READ_COPY_ITEMS], work[WC_SIGNAL_CACHE_READ_CALLS]) << '\n'
                  << "signal_cache_early_return_calls=" << (work[WC_WAITINGQ_CONDITION_SCAN_ITEMS] >= work[WC_SIGNAL_CACHE_READ_CALLS] ? work[WC_WAITINGQ_CONDITION_SCAN_ITEMS] - work[WC_SIGNAL_CACHE_READ_CALLS] : 0) << '\n'
                  << "signal_cache_read_share_of_condition_checks=" << ratio(work[WC_SIGNAL_CACHE_READ_CALLS], work[WC_WAITINGQ_CONDITION_SCAN_ITEMS]) << '\n'
                  << "signal_cache_copy_item_semantics=logical_local_read_items_eliminated_by_const_ref\n"
                  << "[P1BCellQueueSummaryEnd]\n";
    }
    void finish(double cleanup) {
        if (!enabled || !session) return;
        const double total = elapsed(totalStart, Clock::now());
        const char* names[METRIC_COUNT] = {
            "router_configuration", "router_preprocess", "initial_routing_table",
            "trip_preparation", "initial_route_allocation", "dynamic_vehicle_load",
            "update_before_sync", "update_after_sync", "event_handling",
            "departure_insertion", "cell_preprocess", "cell_process_send",
            "cell_postprocess", "virtual_transit", "signal_update", "periodic_output",
            "trajectory_output", "active_cell_refresh", "progress", "routing_rebuild",
            "route_allocation", "route_export"
        };
        // Preserve formatting used by existing simulation logs.
        const std::ios::fmtflags flags = std::cout.flags();
        const std::streamsize precision = std::cout.precision();
        std::cout << std::fixed << std::setprecision(9)
                  << "[PerformanceSummary]\n"
                  << "parent_timers=inclusive_unless_documented_otherwise\n"
                  << "initialization_excludes_measured_routing_setup=true\n"
                  << "simulation_loop_boundary=" << (explicitLoop ? "explicit_driver" : "automatic_first_step_to_close") << '\n'
                  << "total_wall_sec=" << total << '\n'
                  << "initialization_sec=" << initialization << '\n'
                  << "routing_setup_sec=" << routingSetup() << '\n'
                  << "simulation_loop_sec=" << loop << '\n'
                  << "simulation_loop_wall_time=" << loop << '\n'
                  << "cleanup_sec=" << cleanup << '\n';
        for (int i = 0; i < METRIC_COUNT; ++i)
            std::cout << names[i] << "_sec=" << seconds[i] << '\n';
        std::cout << "routing_rebuild_count=" << calls[REBUILD] << '\n'
                  << "route_allocation_count=" << calls[ALLOCATION] << '\n'
                  << "processed_steps=" << steps << '\n'
                  << "steps_per_sec=" << (loop > 0.0 ? steps / loop : 0.0) << '\n'
                  << "simulated_sec=" << steps << '\n'
                  << "simulated_sec_per_wall_sec=" << (loop > 0.0 ? steps / loop : 0.0) << '\n'
                  << "snapshot_available=" << snapshotAvailable << '\n'
                  << "valid_cell_count=" << validCells << '\n'
                  << "active_cell_count_final=" << activeCells << '\n'
                  << "active_cell_ratio_final=" << (validCells ? double(activeCells) / validCells : 0.0) << '\n'
                  << "standby_count_final=" << standby << '\n'
                  << "running_set_count_final=" << runningSet << '\n'
                  << "virtual_transit_count_final=" << virtualTransit << '\n'
                  << "arrived_total=" << arrived << '\n'
                  << "terminated_total=" << terminated << '\n';
        writeQueueSummary();
        std::cout << "[PerformanceSummaryEnd]\n";
        runningq.writeSummary();
        std::cout.flags(flags);
        std::cout.precision(precision);
        session = false;
        enabled = false;
    }
};


class RunningQCall {
    RunningQStats& stats;
    bool observed = false, sampled = false, completed = false;
    bool classified = false, valid = true;
    unsigned phases = 0;
    RunningQStats::Count n = 0, s = 0, m = 0, p = 0;
    RunningQStats::Clock::time_point totalStart, childStart;
    std::array<double, RQ_TIMER_COUNT> duration{};
public:
    RunningQCall(RunningQStats& value, bool sessionActive, long long step)
        : stats(value) {
        if (!sessionActive || !stats.enabled || stats.overflow) return;
        stats.add(stats.callsSeen);
        if (step < 0 || static_cast<RunningQStats::Count>(step) < stats.begin ||
            static_cast<RunningQStats::Count>(step) >= stats.end) return;
        observed = true;
        stats.add(stats.windowCalls);
        sampled = stats.windowCalls % stats.stride == 0;
        if (sampled) {
            stats.add(stats.sampledCalls);
            totalStart = RunningQStats::Clock::now();
        }
    }
    bool active() const noexcept { return observed; }
    void entry(std::size_t size) noexcept {
        if (observed) stats.add(size ? stats.nonemptyCalls : stats.emptyCalls);
    }
    void beginClassification() noexcept {
        if (sampled) childStart = RunningQStats::Clock::now();
    }
    void classifiedGroups(std::size_t total, std::size_t stay,
                          std::size_t move, std::size_t pop) noexcept {
        if (!observed) return;
        if (sampled)
            duration[RQ_CLASSIFICATION] = std::chrono::duration<double>(
                RunningQStats::Clock::now() - childStart).count();
        n = total; s = stay; m = move; p = pop;
        classified = true;
        valid = n >= s && n - s >= m && n - s - m == p;
        phases |= 1;
        stats.add(stats.classifiedCalls);
    }
    void restored() noexcept { if (observed) stats.add(stats.swaps); }
    void beginMove() noexcept { if (sampled) childStart = RunningQStats::Clock::now(); }
    void endMove() noexcept {
        if (!observed) return;
        if (sampled)
            duration[RQ_MOVE] = std::chrono::duration<double>(
                RunningQStats::Clock::now() - childStart).count();
        phases |= 2;
        stats.add(stats.moveGroupsCompleted);
        stats.add(stats.moveCallbacks, m);
    }
    void beginPop() noexcept { if (sampled) childStart = RunningQStats::Clock::now(); }
    void endPop() noexcept {
        if (!observed) return;
        if (sampled)
            duration[RQ_POP] = std::chrono::duration<double>(
                RunningQStats::Clock::now() - childStart).count();
        phases |= 4;
        stats.add(stats.popGroupsCompleted);
        stats.add(stats.popCallbacks, p);
    }
    void complete() noexcept { completed = true; }
    ~RunningQCall() noexcept {
        if (!observed) return;
        if (!completed) {
            stats.add(stats.incompleteCalls);
            if (sampled) stats.add(stats.sampledIncomplete);
            return; // Discard all timing for unwound/unfinished calls.
        }
        stats.add(stats.completedCalls);
        if (!classified || !valid || phases != 7) {
            stats.add(stats.invalidCompleted);
            return;
        }
        stats.add(stats.examined, n);
        stats.add(stats.stay, s);
        stats.add(stats.move, m);
        stats.add(stats.pop, p);
        if (!sampled) return;
        duration[RQ_TOTAL] = std::chrono::duration<double>(
            RunningQStats::Clock::now() - totalStart).count();
        stats.add(stats.sampledCompleted);
        for (int i = 0; i < RQ_TIMER_COUNT; ++i) {
            stats.seconds[i] += duration[i];
            stats.add(stats.timerCalls[i]);
        }
        const double residual = duration[RQ_TOTAL] - duration[RQ_CLASSIFICATION] -
            duration[RQ_MOVE] - duration[RQ_POP];
        if (residual < -1e-12) stats.add(stats.negativeResiduals);
    }
    RunningQCall(const RunningQCall&) = delete;
    RunningQCall& operator=(const RunningQCall&) = delete;
};

inline Metrics& metrics() {
    static Metrics value;
    return value;
}

class Scope {
    Metric metric;
    bool active;
    Metrics::Clock::time_point start;
public:
    explicit Scope(Metric m) : metric(m), active(metrics().enabled && metrics().session) {
        if (active) start = Metrics::Clock::now();
    }
    void stop() {
        if (!active) return;
        metrics().seconds[metric] += Metrics::elapsed(start, Metrics::Clock::now());
        ++metrics().calls[metric];
        active = false;
    }
    ~Scope() { stop(); }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};
} // namespace performance
} // namespace SALT
#endif
