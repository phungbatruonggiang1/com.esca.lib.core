#include "esca/core/errors.hpp"

#include <sdbus-c++/Error.h>

namespace esca::error {

void raise(const char *name, const std::string &message)
{
    throw sdbus::Error(sdbus::Error::Name { name }, message);
}

} // namespace esca::error
