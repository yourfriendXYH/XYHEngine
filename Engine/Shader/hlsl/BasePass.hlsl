cbuffer GlobalConstants : register(b0)
{
    float4x4 m_projViewMatrix;
    float4x4 m_projMatrix;
    float4x4 m_viewMatrix;
    float4x4 m_viewMatrixWithoutTranslate; // 此ViewMatrix不允许带相机偏移 123
    uint4 m_misc0;
    float4 m_cameraPositionWS;
    float4 m_viewDirectionWS;
    float4x4 m_modelMatrices[2];
    float4x4 m_ITModelMatrix[2];
}

void MainVS(
    in float3 inPosition : POSITION,
    in float4 inTangentX : TANGENTX,
    in float4 inTangentZ : TANGENTZ,
    in uint inInstanceID : SV_InstanceID, 
    out float4 outPositionCS : SV_Position,
    out float3 outNormal : NORMAL)
{
    float4 positionMS = float4(inPosition, 1.0f);
    float4 positionWS = mul(positionMS, m_modelMatrices[inInstanceID]);
    positionWS = float4(positionWS.xyz - m_cameraPositionWS.xyz, 1.0f);
    float4 positionVS = mul(positionWS, m_viewMatrixWithoutTranslate);
    outPositionCS = mul(positionVS, m_projMatrix);
    outNormal = mul(float4(inTangentZ.xyz, 0.0f), m_ITModelMatrix[inInstanceID]).xyz;
}

void MainPS(
    in float4 inPosition : SV_Position,
    in float3 inNormal : NORMAL,
    out float4 outRT0 : SV_Target0,
    out float4 outRT1 : SV_Target1,
    out float4 outRT2 : SV_Target2,
    out float4 outRT3 : SV_Target3)
{
    float3 normal = normalize(inNormal) * 0.5 + 0.5;
    
    outRT0 = float4(0.0f, 0.0f, 0.0f, 0.0f);    // SceneColor
    // normal + 0.33333f
    outRT1 = float4(normal, 0.33333f); // GBufferA
    // Metallic + Specular + Roughness + [4 bit 0b1010 | 4 bit ShadingModel]
    uint lastComponent = (10 << 4) | (1);   // 高4bit未知，低4bit ShadingModel
    outRT2 = float4(0.0f, 0.5f, 0.6407f, float(lastComponent) / 255.0f); // GBufferB
    // base color + generic ao
    outRT3 = float4(0.9f, 0.9f, 0.9f, 1.0f);    // GBufferC
}