#version 450
layout(location = 0) out vec2 texCoord;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec4 lightSpaceFragPos;
layout(location = 3) out vec3 tangentSpaceFragPos;
layout(location = 4) out vec3 tangentSpaceViewPos;
layout(location = 5) out vec3 tangentSpacelightDir;
layout(location = 6) out vec4 fragPos;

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

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inTexCoord;
layout(location = 3) in vec4 inTangent;

void main(){
	mat3 normalmatrix = mat3(pushed_Mat.normalMat);
	vec3 N = normalize(normalmatrix * inNormal);
	vec3 T = normalize(normalmatrix * inTangent.xyz);
	vec3 B = normalize(inTangent.w * cross(N,T));
	// tangent space vector = TBN^t * world space vector
	mat3 iTBN = transpose(mat3(T,B,N));

	outNormal = iTBN * N;
	
	vec3 worldPos = (pushed_Mat.model * vec4(inPosition, 1.0f)).xyz;
	
	tangentSpaceFragPos = iTBN * worldPos;
	tangentSpaceViewPos = iTBN * ubo.cameraPos.xyz;
	tangentSpacelightDir = iTBN * ubo.lightDIr.xyz;
	 
	lightSpaceFragPos = ubo.lightSpaceMat * pushed_Mat.model * vec4(inPosition,1.0f);

	gl_Position = ubo.proj * ubo.view * pushed_Mat.model * vec4(inPosition,1.0f);
	fragPos = gl_Position;
	texCoord = inTexCoord;
	
}