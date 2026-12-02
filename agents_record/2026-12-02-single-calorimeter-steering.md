# Single calorimeter measurement per breakpoint run

The public environment variables are `BP_CALO_CONSTRAINT_INPUT` and
`BP_CALO_ENERGY_MODE`, corresponding to Gaudi's `CaloConstraintInput`
and `CaloEnergyMode`. Their default values are `PreReclustering` and
`ElectronPhoton`. The selected PFO snapshot supplies both the charged
and neutral clusters. The alternate charged-cluster hit-matching route
and the same-file paired-fit route have been removed.

`BP_INCLUDE_HCAL` selects ECAL-only or ECAL+HCAL for one run. Comparing
those measurements now uses two output files for the same REC input and
track selection. The existing flat readers retain support for older paired
ROOT files. Only the retired `run_both_calo` and
`charged_ecal_input_clusters` diagnostic branches are dropped from the
previous default schema. Older paired files also contain their original
`ecal_only_*` branches.

Old breakpoint cards require regeneration. Job verification still accepts
the old source key for the snapshot check on already frozen REC-only jobs.
All 82 Python tests and both focused C++ checks for cluster selection and
the FSR tuple passed in the isolated environment.

In the ECAL-only ThreeFamilies run on eeHX REC events 3, 11, 16, and 17,
all 47 valid BP110 results and their validity flags matched the earlier
fit exactly. Flat-tree schemas matched after dropping the two retired
diagnostics. All FSR EDM indices still identified the matching flat
electron states. A separate ECAL-only run with `FinalPFO` and
`ElectronOnly` recorded `EcalCluster` as its source.
