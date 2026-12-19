#include "view.hlsli"

struct Vertex
{
    [[vk::location(0)]] float3 position : POSITION0;
    [[vk::location(1)]] float3 normal : NORMAL0;
    [[vk::location(2)]] float2 texcoord : TEXCOORD0;
    [[vk::location(3)]] float4 position_scale : POSITION1;
    [[vk::location(4)]] float2 surface : TEXCOORD1;
};

Varyings main(Vertex vertex)
{
    Varyings result;
    result.world_position = vertex.position * vertex.position_scale.w + vertex.position_scale.xyz;
    result.world_normal = vertex.normal;
    result.surface = vertex.surface;
    result.position = mul(view.clip_from_world, float4(result.world_position, 1.0));
    return result;
}
