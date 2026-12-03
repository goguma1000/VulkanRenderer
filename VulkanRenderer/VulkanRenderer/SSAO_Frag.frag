#version 450
layout(location = 0) out float outColor;
layout(location = 0) in vec2 texCoord;

layout(set = 0, binding = 0) uniform SSAO_FragUBO {
	float width;
	float height;
	mat4 projection;
	vec4 ssao_kernel[64];
}ubo;
layout(set = 0, binding = 1) uniform sampler2D g_Position;
layout(set = 0, binding = 2) uniform sampler2D g_Normal;
layout(set = 0, binding = 3) uniform sampler2D texNoise; 



void main(){
	const vec2 noiseScale = vec2(ubo.width/4.0, ubo.height/4.0);
	vec3 fragPos = texture(g_Position,texCoord).xyz;
	vec3 normal = normalize(texture(g_Normal, texCoord).xyz);
	vec3 randomVec = texture(texNoise, texCoord * noiseScale).xyz;
	
	vec3 tangent = normalize(randomVec - normal * dot(randomVec, normal));
	vec3 bitangent = cross(normal, tangent);
	mat3 TBN = mat3(tangent,bitangent, normal);
	
	float radius = 0.5f;
	float occlusion = 0.0f;
	for(int i = 0; i <64; i++){
		vec3 samplePos = TBN * ubo.ssao_kernel[i].xyz;
		samplePos = fragPos + samplePos * radius;

		vec4 offset = vec4(samplePos, 1.0);
		offset = ubo.projection * offset; //transform view to clip
		offset.xyz /= offset.w; //perspective divide
		offset.xyz = offset.xyz * 0.5f +0.5f; //transform clip to screen
		
		float sampleDepth = texture(g_Position, offset.xy).z;
		float rangeCheck = smoothstep(0.0f, 1.0f, radius / abs(fragPos.z-sampleDepth));
		occlusion += (sampleDepth >= samplePos.z ? 1.0 : 0.0)*rangeCheck;
	}
	outColor = (1- (occlusion / 64));
}