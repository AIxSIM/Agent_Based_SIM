#ifndef SALT_RECEIVING_DIAGNOSTICS_H
#define SALT_RECEIVING_DIAGNOSTICS_H
// B2-D4: observation only. One Controller/calling thread; no Core ownership.
#include <utils/config.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <fcntl.h>
#include <unistd.h>

namespace SALT { namespace rxdiag {
static const unsigned Slots = 300;
static const unsigned MaxLinks = 16;
static const unsigned RowLimit = 512;
static const unsigned MetadataLimit = 4096;

// Process-level flag, sampled once. OFF/ON comparisons require fresh processes.
inline bool requested() noexcept {
    static const bool value = []() {
        const char* v = std::getenv("SALT_RECEIVING_DIAGNOSTICS");
        return v && std::strcmp(v, "1") == 0;
    }();
    return value;
}
struct Lease {
    std::mutex lifecycle; // begin/finish only, never Cell hooks
    bool active = false;
    std::atomic<bool> foreignCall{false}; // stores only on unsupported paths
};
inline Lease& lease() { static Lease v; return v; }
struct Bank {
    std::string id;
    std::array<std::uint64_t, Slots> count;
    explicit Bank(const std::string& s) : id(s) { count.fill(0); }
};
inline bool label(const std::string& s, unsigned maximum) noexcept {
    if (s.empty() || s.size() > maximum) return false;
    for (unsigned char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
              (c >= 'a' && c <= 'z') || c == '_' || c == '-' || c == '.')) return false;
    return true; // excludes CSV/JSON escapes; labels are never truncated
}
inline FILE* exclusive(const std::string& p) noexcept {
    int fd = ::open(p.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return nullptr;
    FILE* f = ::fdopen(fd, "w");
    if (!f) ::close(fd);
    return f;
}
struct Context {
    const void* controller = nullptr;
    bool active = false, valid = true, frame = false, ended = false;
    bool windowOpen = false, leaseHeld = false;
    const char* reason = "NONE";
    std::int64_t step = -1, last = -1, start = 0, endExclusive = 0;
    std::uint64_t rows = 0, windows = 0;
    std::string run;
    std::vector<Bank> banks; // only configured Links, never the full network
    std::unordered_map<const void*, unsigned> selection;
    FILE* csv = nullptr;
    FILE* coverage = nullptr;
    FILE* manifest = nullptr;
    ~Context() { if (csv) std::fclose(csv); if (coverage) std::fclose(coverage); if (manifest) std::fclose(manifest); }
    void fail(const char* why) noexcept {
        if (valid) { reason = why; std::fprintf(stderr, "[ReceivingDiagnostics] INCOMPLETE: %s\n", why); }
        valid = false;
    }
    bool hasPending() const noexcept {
        for (const Bank& b : banks) for (std::uint64_t n : b.count) if (n) return true;
        return false;
    }
    void increment(unsigned link, unsigned slot, int type) noexcept {
        if (!valid) return;
        if (!frame || link >= banks.size() || slot >= Slots || type < 0 || type > 1) {
            fail("INVALID_ATTRIBUTION"); return;
        }
        std::uint64_t& n = banks[link].count[slot];
        if (n == std::numeric_limits<std::uint64_t>::max()) { fail("SATURATED"); return; }
        ++n;
    }
    bool flush(std::int64_t end, const char* status) noexcept {
        if (!valid || !windowOpen || end <= start) return valid;
        char line[RowLimit + 1];
        for (const Bank& b : banks) for (unsigned k = 0; k < Slots; ++k) {
            const std::uint64_t n = b.count[k];
            if (!n) continue;
            unsigned q = k, mode = 0, type = 0, mask = 0, outcome = 0;
            const char *family = nullptr, *modeName = nullptr, *job = nullptr;
            if (k < 96) {
                family = "TX_EVAL"; outcome = q % 3; q /= 3; mask = q % 8; q /= 8;
                type = q % 2; mode = q / 2;
                modeName = mode ? "LAST" : "NONLAST";
                job = outcome == 0 ? "SEND" : (outcome == 1 ? "CONTINUE" : "STOP");
            } else if (k < 100) {
                family = "RX_ENQUEUE"; q -= 96; type = q % 2; mode = q / 2;
                modeName = mode ? "BOUNDARY" : "INTERNAL"; job = "INSERT";
            } else if (k < 228) {
                family = "RX_EVAL"; q -= 100; outcome = q % 2; q /= 2; mask = q % 16; q /= 16;
                type = q % 2; mode = q / 2;
                modeName = mode ? "BOUNDARY" : "INTERNAL"; job = outcome ? "ACCEPT" : "REJECT";
            } else if (k < 292) {
                family = "RX_COMMIT"; q -= 228; mask = q % 16; q /= 16; type = q % 2; mode = q / 2;
                modeName = mode ? "BOUNDARY" : "INTERNAL"; job = "COMMIT";
            } else {
                family = "RX_ROLLBACK"; q -= 292; outcome = q % 2; q /= 2; type = q % 2; mode = q / 2;
                modeName = mode ? "BOUNDARY" : "INTERNAL"; job = outcome ? "HEAD" : "TAIL";
            }
            // NA is intentional for unevaluated tail rollback and enqueue.
            char maskText[8];
            if (k >= 292 || (k >= 96 && k < 100)) std::strcpy(maskText, "NA");
            else std::snprintf(maskText, sizeof(maskText), "%u", mask);
            int length = std::snprintf(line, sizeof(line), "%s,%lld,%lld,%s,%s,%s,%c,%s,%s,%llu,%s\n",
                run.c_str(), static_cast<long long>(start), static_cast<long long>(end), b.id.c_str(),
                family, modeName, type ? 'E' : 'C', maskText, job,
                static_cast<unsigned long long>(n), status);
            if (length < 0 || static_cast<unsigned>(length) > RowLimit) { fail("ROW_BOUND"); return false; }
            if (!csv || std::fwrite(line, 1, static_cast<unsigned>(length), csv) != static_cast<unsigned>(length)) {
                fail("CSV_WRITE"); return false;
            }
            ++rows;
        }
        try {
            std::ostringstream s;
            s << "{\"version\":\"B2-D4-1\",\"run_id\":\"" << run << "\",\"start\":" << start
              << ",\"end_exclusive\":" << end << ",\"last_completed_step\":" << last
              << ",\"status\":\"" << status << "\",\"unique_vehicles\":\"NOT_COLLECTED\",\"links\":[";
            for (unsigned i = 0; i < banks.size(); ++i) { if (i) s << ','; s << '"' << banks[i].id << '"'; }
            s << "]}\n";
            const std::string text = s.str();
            if (text.size() > MetadataLimit) { fail("METADATA_BOUND"); return false; }
            if (!coverage || std::fwrite(text.data(), 1, text.size(), coverage) != text.size()) { fail("COVERAGE_WRITE"); return false; }
        } catch (...) { fail("DIAGNOSTIC_ALLOCATION"); return false; }
        if (std::fflush(csv) != 0 || std::fflush(coverage) != 0) { fail("FLUSH_IO"); return false; }
        // Only successful serialization permits reset. Failed banks stay resident.
        for (Bank& b : banks) b.count.fill(0);
        ++windows;
        windowOpen = false;
        return true;
    }
};
inline std::unique_ptr<Context>& local() { static thread_local std::unique_ptr<Context> v; return v; }
inline void unsupported() noexcept {
    // No shared numerical state is touched. Owner checks this at finish only.
    if (!lease().foreignCall.exchange(true, std::memory_order_relaxed))
        std::fputs("[ReceivingDiagnostics] unsupported/unbound thread or session; no counter update\n", stderr);
}
struct Sink {
    Context* context;
    unsigned link;
    Sink(Context* c = nullptr, unsigned l = 0) : context(c), link(l) {}
    explicit operator bool() const noexcept { return context && context->valid; }
    void tx(bool last, int type, bool capacity, bool signal, bool saturated, unsigned job) const noexcept {
        if (!context) return;
        if (type < 0 || type > 1 || job > 2) { context->fail("INVALID_TYPE_OR_JOB"); return; }
        unsigned mask = unsigned(capacity) | (unsigned(signal) << 1) | (unsigned(saturated) << 2);
        context->increment(link, ((unsigned(last)*2 + unsigned(type))*8 + mask)*3 + job, type);
    }
    void enqueue(bool first, int type) const noexcept {
        if (!context) return;
        if (type < 0 || type > 1) { context->fail("UNKNOWN_TYPE"); return; }
        context->increment(link, 96 + unsigned(first)*2 + unsigned(type), type);
    }
    void evaluated(bool first, int type, unsigned mask, bool accept) const noexcept {
        if (!context) return;
        if (type < 0 || type > 1 || mask > 15) { context->fail("INVALID_RX_MASK_OR_TYPE"); return; }
        context->increment(link, 100 + ((unsigned(first)*2 + unsigned(type))*16 + mask)*2 + unsigned(accept), type);
    }
    void committed(bool first, int type, unsigned mask) const noexcept {
        if (!context) return;
        if (type < 0 || type > 1 || mask > 15) { context->fail("INVALID_RX_MASK_OR_TYPE"); return; }
        context->increment(link, 228 + (unsigned(first)*2 + unsigned(type))*16 + mask, type);
    }
    void rollback(bool first, int type, bool head) const noexcept {
        if (!context) return;
        if (type < 0 || type > 1) { context->fail("UNKNOWN_TYPE"); return; }
        context->increment(link, 292 + (unsigned(first)*2 + unsigned(type))*2 + unsigned(head), type);
    }
};
inline Sink sink(const void* link) noexcept {
    if (!requested()) return Sink();
    Context* c = local().get();
    if (!c || !c->active || c->ended) { unsupported(); return Sink(); }
    if (!c->valid) return Sink();
    if (!c->frame) { c->fail("UNBOUND_STEP"); return Sink(); }
    auto it = c->selection.find(link);
    return it == c->selection.end() ? Sink() : Sink(c, it->second);
}
inline unsigned receiveMask(bool pass, bool room, bool timeout, bool restrictEvent) noexcept {
    return unsigned(!pass) | (unsigned(!room) << 1) | (unsigned(timeout) << 2) | (unsigned(restrictEvent) << 3);
}

template<class Links>
inline void begin(const void* controller, const Links& links, std::int64_t simEnd,
                  bool distributed, bool visualization) noexcept {
    if (!requested()) return;
    try {
        std::lock_guard<std::mutex> lock(lease().lifecycle);
        if (lease().active) { unsupported(); std::fputs("[ReceivingDiagnostics] active session: enablement rejected\n", stderr); return; }
        if (local() && local()->hasPending()) { std::fputs("[ReceivingDiagnostics] retained unsaved bank: enablement rejected\n", stderr); return; }
        local().reset(new Context());
        Context& c = *local(); c.controller = controller; c.active = true; c.leaseHeld = true;
        lease().active = true; lease().foreignCall.store(false, std::memory_order_relaxed);
#ifdef DISTRIBUTED
        distributed = true;
#endif
        if (distributed || visualization) { c.fail("UNSUPPORTED_EXECUTION_MODE"); return; }
        if (simEnd < 0 || simEnd == std::numeric_limits<std::int64_t>::max()) { c.fail("END_RANGE"); return; }
        c.endExclusive = simEnd + 1;
        const char *env = std::getenv("SALT_RECEIVING_DIAGNOSTICS_LINKS");
        const char *directory = std::getenv("SALT_RECEIVING_DIAGNOSTICS_DIR");
        const char *run = std::getenv("SALT_RECEIVING_DIAGNOSTICS_RUN_ID");
        if (run && ::strnlen(run,65)>64) { c.fail("RUN_ID_BOUND"); return; }
        c.run = run ? run : "b2d4";
        if (!label(c.run,64)) { c.fail("RUN_ID_BOUND"); return; }
        if (!env || !*env || ::strnlen(env,MaxLinks*65+1) > MaxLinks*65) { c.fail("LINK_SELECTION_REQUIRED_DEFAULT_TEN_UNRESOLVED"); return; }
        if (!directory || directory[0] != '/' || ::strnlen(directory,241) > 240) { c.fail("ABSOLUTE_OUTPUT_DIRECTORY_REQUIRED"); return; }
        // At most 16 labels, each <=64 bytes; no full-network diagnostic allocation.
        std::string list(env); std::size_t at = 0;
        std::vector<std::string> ids;
        for (;;) {
            std::size_t comma = list.find(',',at);
            std::string id = list.substr(at,comma == std::string::npos ? comma : comma-at);
            if (!label(id,64) || ids.size() >= MaxLinks) { c.fail("LINK_SELECTION_BOUND"); return; }
            for (const std::string& old : ids) if (old == id) { c.fail("DUPLICATE_LINK_SELECTION"); return; }
            ids.push_back(id);
            if (comma == std::string::npos) break;
            at = comma+1;
        }
        c.banks.reserve(ids.size());
        for (const std::string& id : ids) c.banks.emplace_back(id);
        c.selection.reserve(c.banks.size());
        bool matched[MaxLinks] = {};
        for (auto* p : links) {
            for (unsigned i = 0; i < c.banks.size(); ++i) if (p && p->getID() == c.banks[i].id) {
                if (matched[i] || !c.selection.emplace(static_cast<const void*>(p),i).second) { c.fail("DUPLICATE_NETWORK_ID_OR_POINTER"); return; }
                matched[i] = true;
            }
        }
        if (c.selection.size() != c.banks.size()) { c.fail("SELECTED_LINK_NOT_FOUND_OR_DUPLICATED"); return; }
        const std::string base(directory);
        c.manifest = exclusive(base + "/receiving_diagnostics_manifest.json");
        if (!c.manifest) { c.fail("OUTPUT_COLLISION_OR_OPEN"); return; }
        // Crash-safe initial record never claims a completed diagnostic run.
        if (std::fputs("{\"version\":\"B2-D4-1\",\"status\":\"INCOMPLETE\",\"reason\":\"NO_FINALIZATION\"}\n",c.manifest) < 0 || std::fflush(c.manifest) != 0) { c.fail("MANIFEST_IO"); return; }
        c.csv = exclusive(base + "/receiving_diagnostics.csv");
        c.coverage = exclusive(base + "/receiving_diagnostics_windows.jsonl");
        if (!c.csv || !c.coverage) { c.fail("OUTPUT_COLLISION_OR_OPEN"); return; }
        if (std::fputs("run_id,window_start,window_end_exclusive,owner_link_id,family,mode,vehicle_type,predicate_mask,outcome,count,coverage_status\n",c.csv) < 0 || std::fflush(c.csv) != 0) c.fail("CSV_HEADER_IO");
    } catch (...) {
        if (local()) local()->fail("DIAGNOSTIC_INITIALIZATION_EXCEPTION");
        else std::fputs("[ReceivingDiagnostics] initialization failed\n",stderr);
    }
}
inline void prepare(const void* controller, std::int64_t step, bool distributed) noexcept {
    if (!requested()) return;
    Context* c = local().get();
    if (!c || !c->active || c->ended) { unsupported(); return; }
    if (c->controller != controller) { unsupported(); return; }
    if (!c->valid) return;
    if (distributed || c->frame || step < 0 || step >= c->endExclusive || step != c->last+1) { c->fail("UNSUPPORTED_MODE_OR_STEP_SEQUENCE"); return; }
    const std::int64_t bucket = step - step%600;
    if (c->windowOpen && bucket != c->start && !c->flush(bucket,"OBSERVED")) return;
    if (!c->windowOpen) { c->start = bucket; c->windowOpen = true; }
    c->step = step; c->frame = true;
}
inline void complete(const void* controller, std::int64_t step) noexcept {
    if (!requested()) return;
    Context* c = local().get();
    if (!c || !c->active || c->ended || c->controller != controller) { unsupported(); return; }
    if (!c->valid) return;
    if (!c->frame || c->step != step) { c->fail("INCOMPLETE_STEP"); return; }
    c->last = step; c->frame = false;
}
inline void finish(const void* controller) noexcept {
    if (!requested()) return;
    Context* c = local().get();
    if (!c) { unsupported(); return; }
    if (c->controller != controller) { unsupported(); return; }
    if (c->ended) return;
    // Control-plane load only at close; no atomic operation in supported Cell hooks.
    if (lease().foreignCall.load(std::memory_order_relaxed)) c->fail("FOREIGN_THREAD_OR_SESSION");
    if (c->frame) c->fail("INTERRUPTED_STEP");
    const bool full = c->last+1 == c->endExclusive;
    if (c->valid && c->windowOpen) c->flush(c->last+1, full ? "OBSERVED" : "EARLY_CLOSE");
    if (c->csv && std::fclose(c->csv) != 0) c->fail("CSV_CLOSE_IO");
    c->csv = nullptr;
    if (c->coverage && std::fclose(c->coverage) != 0) c->fail("COVERAGE_CLOSE_IO");
    c->coverage = nullptr;
    if (c->manifest) {
        try {
            std::ostringstream s;
            s << "{\"version\":\"B2-D4-1\",\"run_id\":\"" << c->run << "\",\"status\":\""
              << (c->valid ? (full ? "COMPLETE" : "EARLY_CLOSE") : "INCOMPLETE")
              << "\",\"reason\":\"" << c->reason << "\",\"last_completed_step\":" << c->last
              << ",\"end_exclusive\":" << c->endExclusive << ",\"rows_written\":" << c->rows
              << ",\"windows_flushed\":" << c->windows << ",\"unsaved_bank\":" << (c->hasPending() ? "true" : "false")
              << ",\"unique_vehicles\":\"NOT_COLLECTED\",\"row_cap_bytes\":512,\"window_metadata_cap_bytes\":4096,\"types\":[\"C\",\"E\"],\"slots_per_link\":300,\"links\":[";
            for (unsigned i=0; i<c->banks.size(); ++i) { if (i) s << ','; s << '"' << c->banks[i].id << '"'; }
            s << "]}\n";
            const std::string text=s.str();
            if (text.size()>MetadataLimit || ::ftruncate(::fileno(c->manifest),0)!=0 || std::fseek(c->manifest,0,SEEK_SET)!=0 || std::fwrite(text.data(),1,text.size(),c->manifest)!=text.size() || std::fflush(c->manifest)!=0) c->fail("FINAL_MANIFEST_IO");
        } catch (...) { c->fail("FINAL_MANIFEST_ALLOCATION"); }
        if (std::fclose(c->manifest)!=0) c->fail("MANIFEST_CLOSE_IO");
        c->manifest=nullptr;
    }
    c->active=false; c->ended=true; c->selection.clear();
    if (!c->hasPending()) c->banks.clear(); // failed nonzero banks remain resident, no automatic replay
    if (c->leaseHeld) {
        try { std::lock_guard<std::mutex> lock(lease().lifecycle); lease().active=false; c->leaseHeld=false; }
        catch (...) { std::fputs("[ReceivingDiagnostics] lease finalization failed\n",stderr); }
    }
}
}} // namespace SALT::rxdiag
#endif
