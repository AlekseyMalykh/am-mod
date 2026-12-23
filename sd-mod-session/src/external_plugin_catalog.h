#ifndef AM_EXTERNAL_PLUGIN_CATALOG_H
#define AM_EXTERNAL_PLUGIN_CATALOG_H
#include "external_plugin.h"
namespace am_external {
struct CatalogEntry {
 Descriptor descriptor;
 std::string relative_path,binary_sha256,bundle_sha256,cache_path,error;
 bool available=false;
};
struct CatalogOptions {
 std::string card_root,cache_root;
 // Executable and fixed arguments; never interpreted by a shell.
 // Device: {"/run/mpc-trial-app/app/external-plugin-probe"}.
 std::vector<std::string> probe;
 unsigned timeout_ms=10000;
};
/* Blocking worker operation, never UI/audio. Scans card_root/VST2 Plugins;
 * falls back to the legacy VST2-Plugins name only if the new folder is absent.
 * Copies executable libraries to private RAM; data/resources retain their
 * folder layout and read-only source references. Never executes installers.
 * Each plugin is probed in a separate process with a timeout. */
std::vector<CatalogEntry> scan_catalog(const CatalogOptions&,std::string&error) noexcept;
}
#endif
