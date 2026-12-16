struct DisturbanceContribution {
    Function field;
    Function offset;
};

DisturbanceContribution evaluateDisturbance(Function D, vec2 coefficients) {
    Function F = Function(D.value * coefficients.x, D.gradient * coefficients.x);
    Function O = Function(D.value * coefficients.y, D.gradient * coefficients.y);

    return DisturbanceContribution(F, O);
}

DisturbanceContribution evaluateDisturbance(Function D, DisturbanceGPU properties) {
    return evaluateDisturbance(D, properties.params.xy);
}

DisturbanceContribution addDisturbances(DisturbanceContribution A, DisturbanceContribution B) {
    Function F = Function(A.field.value + B.field.value, A.field.gradient + B.field.gradient);
    Function O = Function(A.offset.value + B.offset.value, A.offset.gradient + B.offset.gradient);

    return DisturbanceContribution(F, O);
}

DisturbanceContribution blendDisturbances(DisturbanceContribution A, DisturbanceContribution B, Function W) {
    Function F = blendFunctions(A.field, B.field, W);
    Function O = blendFunctions(A.offset, B.offset, W);

    return DisturbanceContribution(F, O);
}