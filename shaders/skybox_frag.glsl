#version 410 core

out vec4 FragColor;
uniform vec3 skyColor;

in vec3 TexCoords;

uniform samplerCube skyboxDay;
uniform samplerCube skyboxNight;
uniform float skyboxBlendFactor;// 0 = night, 1 = day

void main()
{
    vec4 dayColor   = texture(skyboxDay, TexCoords).rgba + vec4(0.3);
    vec4 nightColor = texture(skyboxNight, TexCoords).rgba;
    FragColor       = mix(nightColor, dayColor, skyboxBlendFactor);
}