#version 410
in vec3 fragPosition;
in vec3 fragNormal;
in vec2 fragTexCoord;
in mat3 fragTBN;
in float vHeight;

layout(std140) uniform Material// Must match the GPUMaterial defined in src/mesh.h
{
    vec3 kd;
    vec3 ks;
    float shininess;
    float transparency;
    float roughness;
    float metallic;
};

uniform bool useNormalMap;
uniform float normalStrength;
uniform bool normalFlipY;

uniform samplerCube skyboxDay;
uniform samplerCube skyboxNight;
uniform mat4 skyboxRotation;
uniform float skyboxBlendFactor;// 0 = night, 1 = day
uniform bool useEnvironmentalMapping;
uniform float envStrength;


#define NR_MATERIALS 2
struct TerrainMaterial {
    sampler2D mat_albedo;
    sampler2D mat_normal;
    sampler2D mat_specular;
    sampler2D mat_roughness;
    sampler2D mat_ao;
};

uniform TerrainMaterial terrainMaterials[NR_MATERIALS];
uniform bool isTerrain;

struct Light {
    vec3 position;
    vec3 color;
};

#define NR_POINT_LIGHTS 2
uniform Light lights[NR_POINT_LIGHTS];
uniform mat4 lightMVP[NR_POINT_LIGHTS];

uniform bool useShadows;
uniform sampler2D texShadow[NR_POINT_LIGHTS];
uniform float offset = 0.000004;

uniform vec3 viewPos;
uniform bool useDiffuse;
uniform sampler2D colorMap;
uniform bool hasTexCoords;
uniform bool useMaterial;
uniform int  shadingMode;// 0=Default, 1=Lambert, 2=Phong, 3=Blinn

layout(location = 0) out vec4 fragColor;

const float PI = 3.14159265359;

vec3 computeAlbedo() {
    if (hasTexCoords && !useMaterial) {

        if (isTerrain) {
            vec2 tex1UV = fragTexCoord * 2.5;// apply different scale for tex1
            vec2 tex2UV  = fragTexCoord;

            float blendFactor = smoothstep(0, 5.0, vHeight);

            vec4 tex1Color = texture(terrainMaterials[0].mat_albedo, tex1UV);
            vec4 tex2Color  = texture(terrainMaterials[1].mat_albedo, tex2UV);

            if (vHeight < 0.0)
            return vec3(0.6, 0.6, 0.8);// TODO - water

            return mix(tex1Color.rgb, tex2Color.rgb, blendFactor);
        }
        return kd;// TODO - if added textures for meshes
    }
    return kd;
}

vec3 computeSpecular() {
    if (!isTerrain) return ks;

    vec2 uv1 = fragTexCoord * 2.5;
    vec2 uv2 = fragTexCoord;

    float blendFactor = smoothstep(0.0, 5.0, vHeight);

    vec3 spec1 = texture(terrainMaterials[0].mat_specular, uv1).rgb;
    vec3 spec2 = texture(terrainMaterials[1].mat_specular, uv2).rgb;

    return mix(spec1, spec2, blendFactor);
}

float computeRoughness() {
    if (!isTerrain) return roughness;

    vec2 uv1 = fragTexCoord * 2.5;
    vec2 uv2 = fragTexCoord;

    float blendFactor = smoothstep(0.0, 5.0, vHeight);

    float r1 = texture(terrainMaterials[0].mat_roughness, uv1).r;
    float r2 = texture(terrainMaterials[1].mat_roughness, uv2).r;

    return clamp(mix(r1, r2, blendFactor), 0.04, 1.0);
}


float computeAo() {
    if (!isTerrain) return 1.0;

    vec2 uv1 = fragTexCoord * 2.5;
    vec2 uv2 = fragTexCoord;

    float blendFactor = smoothstep(0.0, 5.0, vHeight);

    float r1 = texture(terrainMaterials[0].mat_ao, uv1).r;
    float r2 = texture(terrainMaterials[1].mat_ao, uv2).r;

    return clamp(mix(r1, r2, blendFactor), 0.0, 1.0);
}


vec3 mapNormal() {

    vec2 normalUV1 = fragTexCoord * 2.5;
    vec2 normalUV2 = fragTexCoord * 1;

    vec3 n1 = texture(terrainMaterials[0].mat_normal, normalUV1).rgb * 2.0 - 1.0;
    vec3 n2 = texture(terrainMaterials[1].mat_normal, normalUV2).rgb * 2.0 - 1.0;

    float blendFactor = smoothstep(1.0, 5.0, vHeight);

    if (normalFlipY) {
        n1.g = -n1.g;
        n2.g = -n2.g;
    }

    vec3 blendedNormal = normalize(mix(n1, n2, blendFactor));
    blendedNormal = normalize(fragTBN * mix(vec3(0, 0, 1), blendedNormal, normalStrength));
    return blendedNormal;
}


float lambertTerm(vec3 n, vec3 l) {
    return max(dot(n, l), 0.0);
}

float phongSpecular(vec3 n, vec3 l, vec3 v, float shin) {
    vec3 r = reflect(-l, n);
    return pow(max(dot(r, v), 0.0), shin);
}

float blinnSpecular(vec3 n, vec3 l, vec3 v, float shin) {
    vec3 h = normalize(l + v);
    return pow(max(dot(h, n), 0.0), shin);
}

float D_GGX(float NdotH, float r) {
    float a  = r*r;
    float a2 = a*a;
    float NdotH2 = NdotH*NdotH;
    float denom = PI * pow(NdotH2 * (a2 - 1.0) + 1.0, 2.0);
    return a2 / max(denom, 1e-4);
}
float G_SchlickGGX(float NdotX, float r) {
    float k = pow(r + 1.0, 2.0) / 8.0;
    return NdotX / max(NdotX * (1.0 - k) + k, 1e-4);
}
float G_Smith(float NdotV, float NdotL, float r) {
    return G_SchlickGGX(NdotV, r) * G_SchlickGGX(NdotL, r);
}
vec3  F_Schlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(1.0 - cosTheta, 5.0);
}

vec3 reflection(vec3 n, vec3 i) {
    vec3 R = reflect(i, n);
    vec3 rotatedR = mat3(skyboxRotation) * R;

    vec4 dayColor   = texture(skyboxDay, rotatedR).rgba;
    vec4 nightColor = texture(skyboxNight, rotatedR).rgba;
    vec4 skyboxColor       = mix(nightColor, dayColor, skyboxBlendFactor);

    return skyboxColor.rgb;
}

float shadow(vec3 normal, int lightIndex)
{
    if (!useShadows) return 1.0;

    vec4 fragLightCoord = lightMVP[lightIndex] * vec4(fragPosition, 1.0);
    fragLightCoord.xyz /= fragLightCoord.w;
    fragLightCoord.xyz = fragLightCoord.xyz * 0.5 + 0.5;

    if (fragLightCoord.z > 1.0 || any(lessThan(fragLightCoord.xy, vec2(0.0))) || any(greaterThan(fragLightCoord.xy, vec2(1.0))))
    return 1.0;

    float fragDepth = fragLightCoord.z;

    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(texShadow[lightIndex], 0);
    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            vec2 coord = fragLightCoord.xy + vec2(x, y) * texelSize;
            float pcfDepth = texture(texShadow[lightIndex], coord).r;
            shadow += fragDepth - offset < pcfDepth ? 1.0 : 0.0;
        }
    }

    return shadow / 9.0;
}

void main() {
    vec3 normal = normalize(fragNormal);

    if (useNormalMap)
    normal = mapNormal();
    vec3 viewDir = normalize(viewPos - fragPosition);


    vec3 albedo = computeAlbedo();
    vec3 specular = computeSpecular();
    float rough = computeRoughness();

    vec3 finalColor = vec3(0.0);

    // Loop over all point lights
    for (int i = 0; i < NR_POINT_LIGHTS; ++i) {
        vec3 lightDir = normalize(lights[i].position - fragPosition);
        float diff = lambertTerm(normal, lightDir);
        float blinnSpec = blinnSpecular(normal, lightDir, viewDir, shininess);

        vec3 color = vec3(0.0);

        if (shadingMode == 0) { // Default (Lambert + BlinnPhong)
            color = albedo * diff + specular * blinnSpec;
        } else if (shadingMode == 1) { // Albedo
            color = albedo;
        } else if (shadingMode == 2) { // Lambert
            color = albedo * diff;
        } else if (shadingMode == 3) { // Phong
            if (useDiffuse) color += albedo * diff;
            color += specular * phongSpecular(normal, lightDir, viewDir, shininess);
        } else if (shadingMode == 4) { // Blinn-Phong
            if (useDiffuse) color += albedo * diff;
            color += specular * blinnSpec;
        } else if (shadingMode == 5) { // PBR (GGX)

            float r = clamp(rough, 0.04, 1.0);
            float m = clamp(metallic, 0.0, 1.0);

            vec3 halfVec = normalize(viewDir + lightDir);
            float NdotL = max(dot(normal, lightDir), 0.0);
            float NdotV = max(dot(normal, viewDir), 0.0);
            float NdotH = max(dot(normal, halfVec), 0.0);
            float HdotV = max(dot(halfVec, viewDir), 0.0);

            vec3 F0 = mix(vec3(0.04), albedo, m);
            float D = D_GGX(NdotH, r);
            float G = G_Smith(NdotV, NdotL, r);
            vec3 F = F_Schlick(HdotV, F0);

            vec3 kS = F;
            vec3 kD = (1.0 - kS) * (1.0 - m);

            vec3 spec = (D * G * F) / max(4.0 * NdotL * NdotV, 1e-4);
            vec3 Lo = (kD * albedo / PI + spec)  * NdotL;

            vec3 ambient = albedo * 0.15;

            if (!isTerrain)// do not use pbr for terrain
            color = ambient + Lo;
            else color = albedo * diff + specular * blinnSpec;

        } else {
            color = normal;
        }

        color *= lights[i].color;

        if (useShadows) {
            color *= shadow(normal, i);
        }


        finalColor += color * 0.5;
    }

    if (useEnvironmentalMapping) finalColor += reflection(normal, -viewDir) * metallic * envStrength;

    if (isTerrain && hasTexCoords) finalColor *= computeAo();

    if (hasTexCoords || useMaterial) { fragColor = vec4(clamp(finalColor, 0.0, 1.0), transparency); }
    else { fragColor = vec4(normal, 1); }
}