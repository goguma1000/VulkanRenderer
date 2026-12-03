#version 450
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inTexCoord;
layout(location = 3) in vec4 inTangent;

layout(location = 0) out vec3 outFragPos;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec2 outTexCoord;
layout(location = 3) out mat3 TBN;
layout(location = 6) out mat4 viewMat;

layout(set = 0, binding = 0) uniform VertexShaderUBO{
	mat4 lightSpaceMat;
	mat4 view;
	mat4 proj;
	vec4 cameraPos;
	vec4 lightDIr;
} ubo;

layout(push_constant) uniform VertexShaderPushConstant{
	mat4 model;
	mat4 normalMat;
}pushed_Mat;

void main(){
	vec4 worldPos = pushed_Mat.model * vec4(inPosition,1.0);
	vec4 viewPos = ubo.view * worldPos;
	outFragPos = viewPos.xyz;	
	mat3 normalMatrix = mat3(pushed_Mat.normalMat);
	vec3 N = normalize(normalMatrix * inNormal);
	vec3 T = normalize(normalMatrix * inTangent.xyz);
	vec3 B = normalize(inTangent.w * cross(N,T));
	TBN = mat3(T,B,N);
	outNormal = (ubo.view * vec4(normalMatrix * inNormal, 0.0f)).xyz;
	outTexCoord = inTexCoord;
	viewMat = ubo.view;
	gl_Position = ubo.proj* ubo.view * worldPos;
}