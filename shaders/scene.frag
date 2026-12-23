#version 450

layout(location = 0) in vec3 fragWorldPos;
layout(location = 1) in vec3 fragNormal;
layout(location = 2) in vec2 fragUV;
layout(location = 3) in vec4 fragShadowCoord;

layout(set = 0, binding = 0) uniform SceneUBO {
    mat4 view;
    mat4 proj;
    vec4 camera_pos;
    vec4 light_dir;
    vec4 light_color;
    vec4 ambient;
    vec4 light_counts; // x = point count, y = spot count
} scene;

layout(set = 0, binding = 2) uniform sampler2DShadow shadowMap;

layout(set = 1, binding = 0) uniform ModelUBO {
    mat4 model;
    vec4 albedo;
    vec4 spec_color; // w = shininess
} model;

// Point Lights SSBO
struct PointLight {
    vec3 position; float intensity;
    vec3 color;    float radius;
};
layout(std430, set = 0, binding = 1) buffer PointLightBuffer {
    PointLight lights[];
} point_lights;

// Spot Lights SSBO
struct SpotLight {
    vec3 position;  float intensity;
    vec3 color;     float radius;
    vec3 direction; float inner_cos;
    float outer_cos; float _pad;
};
layout(std430, set = 0, binding = 3) buffer SpotLightBuffer {
    SpotLight lights[];
} spot_lights;

layout(set = 1, binding = 1) uniform sampler2D albedoTexture;

layout(location = 0) out vec4 outColor;

float get_shadow_factor(vec4 shadow_coord) {
    vec3 p = shadow_coord.xyz / shadow_coord.w;
    p.xy = p.xy * 0.5 + 0.5;
    if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0 || p.z < 0.0 || p.z > 1.0)
        return 1.0;
    return texture(shadowMap, p);
}

void main() {
    vec3 N = normalize(fragNormal);
    vec3 V = normalize(scene.camera_pos.xyz - fragWorldPos);
    vec3 alb = texture(albedoTexture, fragUV).rgb;
    vec3 specColor  = model.spec_color.rgb;
    float shininess = model.spec_color.w;
    vec3 ambientLight = scene.ambient.rgb;

    vec3 result = ambientLight * alb;

    // Directional
    vec3 L_dir = normalize(-scene.light_dir.xyz);
    vec3 H_dir = normalize(L_dir + V);
    float diff_dir = max(dot(N, L_dir), 0.0);
    vec3 diffuse_dir = scene.light_color.rgb * alb * diff_dir;
    float spec_dir = pow(max(dot(N, H_dir), 0.0), shininess);
    vec3 specular_dir = scene.light_color.rgb * specColor * spec_dir;
    float shadow = get_shadow_factor(fragShadowCoord);
    result += (diffuse_dir + specular_dir) * shadow;

    // Point Lights
    uint num_point = uint(scene.light_counts.x);
    for (uint i = 0u; i < num_point; i++) {
        vec3 lightVec = point_lights.lights[i].position - fragWorldPos;
        float dist = length(lightVec);
        vec3 L = lightVec / dist;
        vec3 H = normalize(L + V);
        float att = 1.0 / (dist * dist + 0.0001);
        float diff = max(dot(N, L), 0.0);
        vec3 diffuse = point_lights.lights[i].color * alb * diff * att;
        float spec = pow(max(dot(N, H), 0.0), shininess);
        vec3 specular = point_lights.lights[i].color * specColor * spec * att;
        result += (diffuse + specular) * point_lights.lights[i].intensity;
    }

    // Spot Lights
    uint num_spot = uint(scene.light_counts.y);
    for (uint i = 0u; i < num_spot; i++) {
        vec3 lightVec = spot_lights.lights[i].position - fragWorldPos;
        float dist = length(lightVec);
        vec3 L = lightVec / dist;
        vec3 H = normalize(L + V);

        float theta = dot(-L, normalize(spot_lights.lights[i].direction));
        float epsilon = spot_lights.lights[i].inner_cos - spot_lights.lights[i].outer_cos;
        float spot = clamp((theta - spot_lights.lights[i].outer_cos) / max(epsilon, 0.001), 0.0, 1.0);

        float att = 1.0 / (dist * dist + 0.0001);
        float diff = max(dot(N, L), 0.0);
        vec3 diffuse = spot_lights.lights[i].color * alb * diff * att * spot;
        float spec = pow(max(dot(N, H), 0.0), shininess);
        vec3 specular = spot_lights.lights[i].color * specColor * spec * att * spot;
        result += (diffuse + specular) * spot_lights.lights[i].intensity;
    }

    outColor = vec4(result, 1.0);
}