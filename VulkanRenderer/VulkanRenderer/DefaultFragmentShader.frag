#version 450
#extension GL_EXT_nonuniform_qualifier : require
layout(location = 0) out vec4 outColor;

layout(location = 0) in vec2 texCoord;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 lightSpaceFragPos;
layout(location = 3) in vec3 tangentSpaceFragPos;
layout(location = 4) in vec3 tangentSpaceViewPos;
layout(location = 5) in vec3 tangentSpacelightDir;
layout(location = 6) in vec4 fragPos;

struct DirectionalLight{
	vec3 dir;
	float intensity;
	float zNear;
	float zFar;
	float w_Light;
};

layout(set = 1, binding = 0) uniform sampler2D textures[]; 

layout(set=0, binding = 1) uniform FragmentShaderUBO
{
	DirectionalLight dirLight;
	int ssaoEnabled;
}ubo;

layout(set = 0, binding = 2) uniform sampler2D shadowMap;
layout(set = 0, binding = 3) uniform sampler2D ssaoTexture;



layout(std140, push_constant) uniform TextureIndexPushConstant{
layout(offset = 128)
	int diffTexIdx;
	int specTexIdx;
	int bumpMapIdx;
	int normalMapIdx;
	int emissionMapIdx;
	int opacityMapIdx;
	int roughnessMapIdx;
	int metalnessMapIdx;
	int ambOcclMapIdx;
	int armMapIdx;
}texIDX;

const float PI = 3.1415926;
int blockerSampleCount = 64;
int shadowSampleCount = 64;

float rand(vec2 co){
	return fract(sin(dot(co.xy,vec2(12.9898, 78.233))) * 43758.5453);
}
vec2 VogelSample(int idx, int sampleCount, float offset){
    float i = float(idx);
	float goldenAngle = 2.4f;
	float r = sqrt(i + 0.5f) / sqrt(sampleCount);
	float theta = goldenAngle * i + offset;
	return vec2(r*cos(theta), r * sin(theta));
}

float BlockerSearch(vec3 projCoord, vec2 searchR){
	float randomOffset = rand(gl_FragCoord.xy) *2* PI;
	float D_blocker = 0.0f;
	int count = 0;
	for(int i = 0; i< blockerSampleCount; i++){
		vec2 offset = VogelSample(i, blockerSampleCount,randomOffset) * searchR ;
		float D_shadowMap =  texture(shadowMap, projCoord.xy + offset).r;
		if(D_shadowMap < projCoord.z){
			D_blocker += D_shadowMap;
			count++;
		}
	}
	if(count == 0) return 1.0f;
	return D_blocker / float(count);
}

float PCF(vec3 projCoord, vec2 W_penumbra){
	float result = 0.0f;
	float randomOffset = rand(gl_FragCoord.xy)*2 * PI;
	for(int i = 0; i< shadowSampleCount; i++){
		if(texture(shadowMap, projCoord.xy + W_penumbra* VogelSample(i, shadowSampleCount,randomOffset)).r> projCoord.z ){
			result += 1.0f;
		}
	}
	return  result / float(shadowSampleCount);
}

float PCSS(vec4 lightSpaceFragPos){
	float shadow = 1.0f;
	float W_light = ubo.dirLight.w_Light;
	float zNear = ubo.dirLight.zNear;
	float zFar =  ubo.dirLight.zFar;
	vec3 projCoord = lightSpaceFragPos.xyz / lightSpaceFragPos.w;
	projCoord =  vec3(projCoord.xy * 0.5f + vec2(0.5f), projCoord.z); 
	float D_frag = projCoord.z;
	float z_Frag = D_frag * (zFar - zNear) + zNear;
	vec2 searchR =  vec2(W_light) / 1.5; //1.5 == frustum widht
	float D_blocker = BlockerSearch(projCoord,searchR);
    if(D_blocker >= D_frag) return 1.0f;
	float z_Blocker = D_blocker * (zFar - zNear) + zNear;
	float deltaZ = z_Frag - z_Blocker;
	float W_penumbra = W_light * deltaZ / 1.5;
	return PCF(projCoord, vec2(W_penumbra));
}

float ShadowCalculation(vec4 lightSpaceFragPos){
	//perform perspective divide
	//when using orthographic projection, it is meaningless
	vec3 projCoords = lightSpaceFragPos.xyz / lightSpaceFragPos.w;
	//convert cliped Coordinate[-1,1] -> NDC [0,1]
	projCoords =  vec3(projCoords.xy * 0.5f + vec2(0.5f), projCoords.z); 
	float closestDepth = texture(shadowMap, projCoords.xy).r;
	float currentDepth = projCoords.z;
	return closestDepth < currentDepth ? 0.0f : 1.0f;
}
float GetAO(){
	float AO = 1.0f;
	vec2 screenUV = gl_FragCoord.xy / vec2(textureSize(ssaoTexture,0));
	AO = texture(ssaoTexture,screenUV).r;
	return AO;
}
void main(){
	vec3 texColor = vec3(1.0f);
	if(texIDX.diffTexIdx >= 0) texColor = texture(textures[texIDX.diffTexIdx],texCoord).rgb;
	vec3 arm = vec3(1.0f, 0.0f, 0.0f);
	if(texIDX.armMapIdx >= 0) arm = texture(textures[texIDX.armMapIdx],texCoord).rgb;

	//calculate lighting in lightspace
	vec3 N = normalize(inNormal);
	if(texIDX.normalMapIdx >=0) {
		N = texture(textures[texIDX.normalMapIdx],texCoord).rgb;
		N  = N * 2.0f - vec3(1.0f);
	}
	vec3 dir = normalize(-tangentSpacelightDir);
	vec3 R =   normalize(2*dot(N,dir)*N - dir);
	vec3 view = normalize(tangentSpaceViewPos - tangentSpaceFragPos);
	float shadow = PCSS(lightSpaceFragPos);
	
	float diff = max(dot(dir,N),0);
	vec3 diffuse = vec3(1.0f) * diff; 
	float spec = pow(max(dot(view,R), 0), 64.0f);
	float roughness = arm.g;
	if(texIDX.roughnessMapIdx >=0) roughness = texture(textures[texIDX.roughnessMapIdx], texCoord).r;
	vec3 specular = (1-roughness) *spec * vec3(1.0f);
	float AO = 1.0f;
	if(ubo.ssaoEnabled != 0) AO = GetAO();
	vec3 ambient = arm.r * AO * vec3(0.15f);
	vec3 color = (ambient + shadow *(diffuse + specular)) * texColor;
	outColor = vec4(color,1);

}