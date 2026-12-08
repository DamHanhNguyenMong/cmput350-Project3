uniform sampler2D texture;
uniform float glow;  // 0 = normal, 1 = full purple

void main() {
    vec4 pixel = texture2D(texture, gl_TexCoord[0].xy);
    vec3 purple = vec3(0.7, 0.0, 1.0);
    pixel.rgb = mix(pixel.rgb, purple, glow * 0.5);
    gl_FragColor = pixel * gl_Color;
}