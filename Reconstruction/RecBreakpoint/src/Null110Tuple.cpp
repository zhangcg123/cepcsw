#include "Null110Reference.h"
#include "edm4hep/TrackState.h"
#include "TTree.h"
#include <limits>

namespace breakpoint {
void Null110Reference::book(TTree& tree, const std::string& prefix) {
  auto branch=[&](const char* suffix, auto* value) {
    tree.Branch((prefix+suffix).c_str(),value);
  };
  branch("status",&status);

  branch("fit_status",&fitStatus);
  branch("resolved_ecal_sum_applied",&resolvedEcalSum);
  branch("attempt_status",&attemptStatus);

  branch("measurement_dimensions",&measurementDimensions);
  branch("chi2",&chi2); branch("log_determinant",&logDeterminant);
  branch("pt",&pt); branch("pt_error",&ptError);
  branch("electron_ip_parameters",&ipParameters);
  branch("electron_ip_covariance",&ipCovariance);
  branch("ip_reference_point",&ipReferencePoint); branch("ip_time",&ipTime);
  branch("ip_location",&ipLocation);

  branch("error",&error);
}

void Null110Reference::appendIP(const edm4hep::TrackState* state) {
  if (state) {
    ipParameters.insert(ipParameters.end(), {state->D0,state->phi,state->omega,state->Z0,state->tanLambda});
    ipCovariance.insert(ipCovariance.end(),state->covMatrix.begin(),state->covMatrix.end());
    ipReferencePoint.insert(ipReferencePoint.end(),
        {state->referencePoint.x,state->referencePoint.y,state->referencePoint.z});
    ipTime.push_back(state->time); ipLocation.push_back(state->location);
  } else {
    const double nan=std::numeric_limits<double>::quiet_NaN();
    ipParameters.insert(ipParameters.end(),5,nan);
    ipCovariance.insert(ipCovariance.end(),21,nan);
    ipReferencePoint.insert(ipReferencePoint.end(),3,nan);
    ipTime.push_back(nan); ipLocation.push_back(-1);
  }
}
} // namespace breakpoint
