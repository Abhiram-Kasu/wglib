struct DrawUniforms {
    mvp: mat4x4<f32>,
    normal_matrix: mat3x3<f32>,
}

@group(0) @binding(0) var<uniform> draw: DrawUniforms;

struct VertexInput {
    @location(0) position: vec3<f32>,
    @location(1) color: vec3<f32>,
    @location(2) normal: vec3<f32>,
}

struct VertexOutput {
    @builtin(position) position: vec4<f32>,
    @location(0) color: vec3<f32>,
    @location(1) world_normal: vec3<f32>,
}

@vertex
fn vertexMain(input: VertexInput) -> VertexOutput {
    var output: VertexOutput;
    output.position = draw.mvp * vec4<f32>(input.position, 1.0);
    output.color = input.color;
    output.world_normal = draw.normal_matrix * input.normal;
    return output;
}

struct FragmentInput {
    @builtin(position) position: vec4<f32>,
    @builtin(front_facing) front_facing: bool,
    @location(0) color: vec3<f32>,
    @location(1) world_normal: vec3<f32>,
}

@fragment
fn fragmentMain(input: FragmentInput) -> @location(0) vec4<f32> {
    // One fixed directional light. The ambient floor keeps unlit faces visible.
    let light_dir = normalize(vec3<f32>(0.5, 1.0, 0.35));
    let normal_length = length(input.world_normal);
    var diffuse = 0.0;
    if (normal_length > 0.0) {
        // Double-sided draws shade the back face with the flipped normal.
        let facing = select(-1.0, 1.0, input.front_facing);
        diffuse = max(dot(facing * input.world_normal / normal_length, light_dir), 0.0);
    }
    let lit = input.color * (0.25 + 0.75 * diffuse);
    return vec4<f32>(lit, 1.0);
}
