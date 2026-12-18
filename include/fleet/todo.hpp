#pragma once
#include <stdexcept>
#include <string>

//Marks a function whose body is still to be written.
#define FLEET_TODO() throw std::logic_error(std::string("not implemented: ") + __func__)
