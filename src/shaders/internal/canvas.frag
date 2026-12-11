#version 410 core

layout (location = 0) out vec4 o_FragColor;

in vec2 v_TexCoords;

uniform sampler2D u_TextureMap;
uniform vec3 u_Color;
uniform float u_Opacity;
uniform bool u_TextureIsSRGB;

vec3 linearToSRGB(vec3 c) {
    vec3 lo = c * 12.92;
    vec3 hi = 1.055 * pow(max(c, 0.0), vec3(1.0 / 2.4)) - 0.055;
    return mix(hi, lo, vec3(lessThanEqual(c, vec3(0.0031308))));
}

void main() {
    vec4 texel = texture(u_TextureMap, v_TexCoords);
    if (u_TextureIsSRGB) texel.rgb = linearToSRGB(texel.rgb);
    o_FragColor = vec4(texel.rgb * u_Color, texel.a * u_Opacity);
}
