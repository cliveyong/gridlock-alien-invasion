#version 330 core
out vec4 fragColor;

uniform vec4 ourColor;

in vec2 TexCoord;
uniform sampler2D ourTexture;

void main()
{
   // fragColor = vec4(1.0f, 0.0f, 0.0f, 1.0f);	// red
   // fragColor = ourColor;
   fragColor = texture(ourTexture, TexCoord);
};