#include "Draw.slang"
#include "Scene.slang"

namespace Helix
{

struct PushConstant
{
    GpuDrawBatch* drawBatchItem;
    Scene* scene;
};

}
[[vk::push_constant]] Helix.PushConstant pc;
