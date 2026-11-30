#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in float aMat;

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;

out vec3 vPos;
out vec3 vNormal;
out float vMat;

void main()
{
    vPos    = vec3(uModel * vec4(aPos, 1.0));
    vNormal = mat3(uModel) * aNormal;
    vMat    = aMat;
    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);
}
