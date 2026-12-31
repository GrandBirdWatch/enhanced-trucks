// VISE watches additions and changes but dropping a file does not stop its
// session. A replacement with zero registrations retires the previous session.
#include <vise.h>

VISE_PLUGIN_ENTRY(const vise_host_api_v1 *host, vise_plugin_info_v1 *info) {
    if (!vise_host_compatible(host) || !info || !host->log)
        return VISE_ERR_ABI_MISMATCH;
    constexpr char message[] = "Enhanced Trucks inactive (no callbacks).";
    *info = {sizeof(*info), VISE_ABI_MAJOR, VISE_ABI_MINOR,
             {"Enhanced Trucks", 15}, {"off", 3}, {"gta6mod", 7}};
    host->log(host->ctx, VISE_LOG_INFO, {message, sizeof(message)-1});
    return VISE_OK;
}
