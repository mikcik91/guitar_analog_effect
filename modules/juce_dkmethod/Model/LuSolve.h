#pragma once

#include <cmath>
#include <utility>

namespace dkm
{

/** Dense linear solver for small square systems.

    The DK-Method only ever needs to solve small square systems (one
    per circuit node, plus the Newton-Raphson Jacobian) and to invert
    the conductance matrix once at prepare time. Armadillo routes both
    operations through LAPACK, which is hard to ship on every platform,
    so this header provides a self-contained LU solver with partial
    pivoting. For the tiny matrices used here (< 20 x 20) this is
    more than fast enough.
*/

inline arma::mat luSolve (const arma::mat& A, const arma::mat& b)
{
    const arma::uword n = A.n_rows;
    jassert (A.n_rows == A.n_cols && b.n_rows == n && b.n_cols == 1);

    arma::mat M (A);
    arma::mat x (b);

    for (arma::uword col = 0; col < n; ++col)
    {
        // Partial pivoting: find the row with the largest magnitude
        arma::uword pivot = col;
        for (arma::uword row = col + 1; row < n; ++row)
            if (std::abs (M (row, col)) > std::abs (M (pivot, col)))
                pivot = row;

        if (pivot != col)
        {
            for (arma::uword c = 0; c < n; ++c)
                std::swap (M (col, c), M (pivot, c));
            std::swap (x (col, 0), x (pivot, 0));
        }

        const double d = M (col, col);
        if (d == 0.0)
            return arma::zeros<arma::mat> (n, 1);

        for (arma::uword row = col + 1; row < n; ++row)
        {
            const double factor = M (row, col) / d;
            M (row, col) = 0.0;

            for (arma::uword c = col + 1; c < n; ++c)
                M (row, c) -= factor * M (col, c);

            x (row, 0) -= factor * x (col, 0);
        }
    }

    // Back substitution
    for (arma::uword r = n; r-- > 0;)
    {
        double sum = x (r, 0);
        for (arma::uword c = r + 1; c < n; ++c)
            sum -= M (r, c) * x (c, 0);

        x (r, 0) = sum / M (r, r);
    }

    return x;
}

/** Invert a small square matrix by solving A * X = I column by column. */
inline arma::mat luInvert (const arma::mat& A)
{
    const arma::uword n = A.n_rows;
    jassert (A.n_rows == A.n_cols);

    arma::mat X (n, n, arma::fill::zeros);

    for (arma::uword col = 0; col < n; ++col)
    {
        arma::mat e (n, 1, arma::fill::zeros);
        e (col, 0) = 1.0;
        X.col (col) = luSolve (A, e);
    }

    return X;
}

} // namespace dkm
