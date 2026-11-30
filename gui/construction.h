#pragma once

#include <stddef.h>

#define WRSR_GUI_CONSTRUCTION_SERVICE "wrsr.gui.construction"
#define WRSR_GUI_CONSTRUCTION_VERSION 1u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WrsrGuiConstructionApi {
    size_t size;
    // Queue an edit during TsmPluginStart. Keys are native category and tool
    // identifiers. A null beforeTool places the tool last. Returns nonzero
    // when queued. Missing keys are reported when the palette is rebuilt.
    int (*moveTool)(const char* category, const char* tool, const char* beforeTool);
    // Add an existing stock tool, including a variant, as an entry in another category.
    int (*addStockTool)(const char* category, const char* tool, const char* beforeTool);
} WrsrGuiConstructionApi;

#ifdef __cplusplus
}
#endif
