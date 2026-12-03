#version 450
layout(location = 0) out float outColor;
layout(location = 0) in vec2 texCoord;

layout(set = 0, binding = 0) uniform sampler2D ssaoTexture;

void main(){
	float result = 0;
	vec2 texelSize = 1.0 / textureSize(ssaoTexture,0);
	int range = 2;
	for(int y = -range; y < range + 1; y++){
		for(int x = -range; x < range + 1; x++){
			vec2 offset = vec2(float(x), float(y)) * texelSize;
			result += texture(ssaoTexture,texCoord + offset).r;
		}
	}
	outColor = result / ((range * 2 +1) * (range * 2 + 1));
}