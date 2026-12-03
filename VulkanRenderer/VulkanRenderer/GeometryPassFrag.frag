#version 450
#extension GL_EXT_nonuniform_qualifier : require
layout(location = 0) out vec4 outPosition;
layout(location = 1) out vec4 outNormal;

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inTexCoord;
layout(location = 3) in mat3 TBN;
layout(location = 6) in mat4 viewMat;

layout(set = 1, binding = 0) uniform sampler2D textures[]; 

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
}texIDX;

void main(){

	if(texIDX.normalMapIdx >= 0){
		vec3 N = texture(textures[texIDX.normalMapIdx],inTexCoord).xyz * 2.0f - vec3(1.0f);
		vec3 worldSpaceN = normalize(TBN * N.xyz);
		vec4 viewSpaceN = normalize(viewMat * vec4(worldSpaceN,0.0f));
		outNormal = viewSpaceN;
	}
	else {
		outNormal = vec4(inNormal, 1);
	}
	outPosition = vec4(inPosition,1.0f);
}