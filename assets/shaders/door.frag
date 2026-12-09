uniform sampler2D texture;
uniform float tint;  // 0 = dark, 1 = gold

void main() {
    vec4 pixel = texture2D(texture, gl_TexCoord[0].xy);
    vec3 gold = vec3(1.0, 0.8, 0.2);
    vec3 dark = vec3(0.1, 0.1, 0.15);
    vec3 target = mix(dark, gold, tint);
    pixel.rgb = mix(pixel.rgb, target, 0.5);
    gl_FragColor = pixel * gl_Color;
}