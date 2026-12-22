#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;

// Set 0: Scene
layout(set = 0, binding = 0) uniform SceneUBO {
    mat4 view;
    mat4 proj;
    vec4 camera_pos;
    vec4 light_dir;
    vec4 light_color;
    vec4 ambient;
    vec4 light_counts;
} scene;

// Set 1: Model
layout(set = 1, binding = 0) uniform ModelUBO {
    mat4 model;
    vec4 albedo;
    vec4 spec_color;   // w = shininess
} model;

layout(push_constant) uniform PushConstants {
    mat4 light_space;
} push;

layout(location = 0) out vec3 fragWorldPos;
layout(location = 1) out vec3 fragNormal;
layout(location = 2) out vec2 fragUV;
layout(location = 3) out vec4 fragShadowCoord;

void main() {
    vec4 worldPos = model.model * vec4(inPosition, 1.0);

    fragWorldPos = worldPos.xyz;
    fragNormal = mat3(transpose(inverse(model.model))) * inNormal;
    fragUV = inUV;
    fragShadowCoord = push.light_space * worldPos;

    gl_Position = scene.proj * scene.view * worldPos;
}