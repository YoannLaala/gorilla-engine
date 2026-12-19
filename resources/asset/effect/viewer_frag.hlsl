#include "view.hlsli"

[[vk::binding(0, 0)]] TextureCube environment_map;
[[vk::binding(1, 0)]] SamplerState environment_sampler;

static const float pi = 3.14159265;

float3 reflectance(float cosine, float3 base)
{
    return base + (1.0 - base) * pow(1.0 - saturate(cosine), 5.0);
}

float geometry(float cos_angle, float slope)
{
    return cos_angle / lerp(cos_angle, 1.0, slope);
}

float3 shade(float3 normal, float3 eye, float3 light, float3 color, float metallic, float roughness)
{
    const float3 halfway = normalize(eye + light);
    const float n_eye = max(dot(normal, eye), 0.001);
    const float n_light = max(dot(normal, light), 0.0);
    const float n_half = saturate(dot(normal, halfway));
    const float alpha_squared = pow(roughness, 4.0);
    const float slope = pow(roughness + 1.0, 2.0) * 0.125;
    const float distribution = alpha_squared / (pi * pow(n_half * n_half * (alpha_squared - 1.0) + 1.0, 2.0));
    const float3 fresnel = reflectance(dot(halfway, eye), lerp(0.04.xxx, color, metallic));
    const float3 specular = distribution * geometry(n_eye, slope) * geometry(n_light, slope)
        * fresnel / max(4.0 * n_eye * n_light, 0.001);
    return ((1.0 - fresnel) * (1.0 - metallic) * color / pi + specular) * n_light;
}

float4 main(Varyings input) : SV_Target
{
    const float3 color = float3(0.65, 0.03, 0.025);
    const float metallic = input.surface.x;
    const float roughness = max(input.surface.y, 0.05);
    const float3 normal = normalize(input.world_normal);
    const float3 eye = normalize(view.eye.xyz - input.world_position);
    const float3 to_point = view.point_light.xyz - input.world_position;
    const float3 bounce = reflect(-eye, normal);
    const float3 environment = view.environment.rgb * view.environment.a;
    const float3 sky = environment_map.Sample(environment_sampler, bounce).rgb;
    const float3 diffuse = environment * color * (1.0 - metallic) * 0.35;
    const float3 indirect = environment * lerp(sky, 0.5.xxx, roughness)
        * reflectance(dot(normal, eye), lerp(0.04.xxx, color, metallic)) * lerp(1.0, 0.4, roughness);
    const float3 sun = shade(normal, eye, normalize(view.directional_light.xyz), color, metallic, roughness)
        * view.directional_light.w;
    const float3 local = shade(normal, eye, normalize(to_point), color, metallic, roughness)
        * view.point_light.w / max(dot(to_point, to_point), 1.0);
    const float3 radiance = sun + local + diffuse + indirect;
    return float4(radiance / (radiance + 1.0), 1.0);
}
