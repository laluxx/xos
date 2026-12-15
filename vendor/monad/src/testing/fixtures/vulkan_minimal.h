#ifndef MONAD_TEST_VULKAN_MINIMAL_H
#define MONAD_TEST_VULKAN_MINIMAL_H

#include <stdint.h>

/* Minimal Vulkan-shaped ABI surface for the foreign-layout regression test.
 * The test exercises Monad's handling of nested structs, inline fixed arrays,
 * pointer-shaped handles, and C function arguments; it intentionally does not
 * depend on the host Vulkan SDK. */
typedef uint32_t VkStructureType;
typedef uint32_t VkPipelineShaderStageCreateFlags;
typedef uint32_t VkShaderStageFlagBits;
typedef uint32_t VkPipelineColorBlendStateCreateFlags;
typedef uint32_t VkBool32;
typedef uint32_t VkLogicOp;
typedef const char *VkShaderModule;
typedef const char *VkCommandBuffer;

typedef struct VkSpecializationInfo VkSpecializationInfo;
typedef struct VkPipelineColorBlendAttachmentState VkPipelineColorBlendAttachmentState;

typedef struct VkPipelineShaderStageCreateInfo {
    VkStructureType sType;
    const void *pNext;
    VkPipelineShaderStageCreateFlags flags;
    VkShaderStageFlagBits stage;
    VkShaderModule module;
    const char *pName;
    const VkSpecializationInfo *pSpecializationInfo;
} VkPipelineShaderStageCreateInfo;

typedef struct VkOffset2D {
    int32_t x;
    int32_t y;
} VkOffset2D;

typedef struct VkExtent2D {
    uint32_t width;
    uint32_t height;
} VkExtent2D;

typedef struct VkRect2D {
    VkOffset2D offset;
    VkExtent2D extent;
} VkRect2D;

typedef struct VkPipelineColorBlendStateCreateInfo {
    VkStructureType sType;
    const void *pNext;
    VkPipelineColorBlendStateCreateFlags flags;
    VkBool32 logicOpEnable;
    VkLogicOp logicOp;
    uint32_t attachmentCount;
    const VkPipelineColorBlendAttachmentState *pAttachments;
    float blendConstants[4];
} VkPipelineColorBlendStateCreateInfo;

#define VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO 18
#define VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO 26
#define VK_SHADER_STAGE_VERTEX_BIT 0x00000001u
#define VK_SHADER_STAGE_FRAGMENT_BIT 0x00000010u
#define VK_LOGIC_OP_COPY 3

/* A libc-backed pointer-taking function keeps the test's native pointer-load
 * path linkable without requiring libvulkan. */
int puts(const char *s);

#endif
