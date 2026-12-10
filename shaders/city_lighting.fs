#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
out vec4 finalColor;
uniform sampler2D texture0;
void main() {
    vec2 uv = fragTexCoord;
    vec4 c = texture(texture0, uv) * fragColor;
    float vignette = 1.0 - 0.25 * dot(uv - vec2(0.5), uv - vec2(0.5));
    float scan = 0.985 + 0.015 * sin(uv.y * 900.0);
    c.rgb *= vignette * scan;
    c.rgb = pow(max(c.rgb, vec3(0.0)), vec3(0.94));
    c.rgb = mix(c.rgb, c.rgb * vec3(1.02, 1.00, 1.06), 0.18);
    finalColor = c;
}
