/**
    BEGIN_JUCE_MODULE_DECLARATION

    ID:             juce_dkmethod
    vendor:         Rossi, J., Macak, J.
    version:        0.1
    name:           JUCE DK-Method
    description:    A JUCE module for analog emulation using the DK-Method.
    license:        GPLv3

    dependencies:       juce_core, juce_audio_basics, juce_dsp
    OSXFrameworks:      Accelerate
    minimumCppStandard: 14

    END_JUCE_MODULE_DECLARATION
*/

#pragma once
#define JUCE_DKMETHOD_H_INCLUDED

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

/** Armadillo is used header-only on every platform (no wrapper library
    and no LAPACK/BLAS). The linear solves and the matrix inversion are
    handled by the built-in LU solver in Model/LuSolve.h.
*/
#ifndef ARMA_DONT_USE_WRAPPER
 #define ARMA_DONT_USE_WRAPPER
#endif

#ifndef ARMA_DONT_USE_LAPACK
 #define ARMA_DONT_USE_LAPACK
#endif

#ifndef ARMA_DONT_USE_BLAS
 #define ARMA_DONT_USE_BLAS
#endif

#include <armadillo>

using namespace juce;

#include "Components/Component.h"
#include "Components/ComponentFactory.h"
#include "Model/Model.h"
#include "Model/LuSolve.h"
