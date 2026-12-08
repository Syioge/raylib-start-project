#version 330

in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float time;
out vec4 finalColor;

void main()
{
    vec4 texel = texture(texture0, fragTexCoord)*fragColor*colDiffuse;
    vec2 tileUV = fract(fragTexCoord);
    float scan = 0.985 + 0.015*sin(tileUV.y*900.0 + time*1.7);
    finalColor = vec4(texel.rgb*scan, texel.a);
}
