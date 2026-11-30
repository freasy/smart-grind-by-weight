#pragma once

// Logs free internal RAM (task stacks, BLE host and DMA buffers live there).
// Cheap enough to stay in production builds; used at boot, around the profile
// editor pages and at the end of a grind to watch the internal heap budget.
void log_internal_heap(const char* context);
