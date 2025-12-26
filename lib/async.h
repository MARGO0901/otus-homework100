#pragma once

#include <cstddef>
#include <iostream>
#include <atomic>
#include <future>

namespace async {

using handle_t = void *;

handle_t connect(std::size_t bulk);
void receive(handle_t handle, const char *data, std::size_t size);
void printLastSimbols(handle_t handle);

}
