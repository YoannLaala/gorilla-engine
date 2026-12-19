struct View
{
    column_major float4x4 clip_from_world;
    float4 eye;
    float4 point_light;
    float4 directional_light;
    float4 environment;
};

[[vk::push_constant]] View view;

struct Varyings
{
    float4 position : SV_Position;
    [[vk::location(0)]] float3 world_position : POSITION0;
    [[vk::location(1)]] float3 world_normal : NORMAL0;
    [[vk::location(2)]] float2 surface : TEXCOORD0;
};
