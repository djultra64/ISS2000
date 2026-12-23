// Original project work: djultra64.
#pragma once
#include <mutex>
namespace iss2000 {
// Held while settings files are replaced, so a forced exit can wait for the save to
// finish. Recursive: the two-file save stages its copies through the single-file one.
inline std::recursive_timed_mutex persistence_mutex;
}
