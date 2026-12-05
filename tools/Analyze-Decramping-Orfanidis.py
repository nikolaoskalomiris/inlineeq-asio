#!/usr/bin/env python3
"""
Offline comparison of InlineEQ's accepted RBJ peaking filters with the
Orfanidis prescribed-Nyquist-gain parametric EQ design.

This tool does not alter runtime code or presets. Shelving filters are
intentionally out of scope until a separately justified shelf design exists.
"""

import argparse
import cmath
import json
import math
from pathlib import Path

PI = math.pi
REFERENCE_RATES = (44100.0, 48000.0, 96000.0, 192000.0)


def q_to_octaves(q):
    return 2.0 * math.asinh(1.0 / (2.0 * q)) / math.log(2.0)


def rbj(filter_definition, sample_rate):
    filter_type = filter_definition["type"].upper()
    frequency = float(filter_definition["frequencyHz"])
    gain_db = float(filter_definition["gainDb"])
    q = float(filter_definition["q"])

    A = 10.0 ** (gain_db / 40.0)
    omega = 2.0 * PI * frequency / sample_rate
    sn = math.sin(omega)
    cs = math.cos(omega)
    alpha = sn / (2.0 * q)
    beta = 2.0 * math.sqrt(A) * alpha

    if filter_type == "PK":
        b0 = 1.0 + alpha * A
        b1 = -2.0 * cs
        b2 = 1.0 - alpha * A
        a0 = 1.0 + alpha / A
        a1 = -2.0 * cs
        a2 = 1.0 - alpha / A
    elif filter_type == "LSC":
        b0 = A * ((A + 1.0) - (A - 1.0) * cs + beta)
        b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cs)
        b2 = A * ((A + 1.0) - (A - 1.0) * cs - beta)
        a0 = (A + 1.0) + (A - 1.0) * cs + beta
        a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cs)
        a2 = (A + 1.0) + (A - 1.0) * cs - beta
    elif filter_type == "HSC":
        b0 = A * ((A + 1.0) + (A - 1.0) * cs + beta)
        b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cs)
        b2 = A * ((A + 1.0) + (A - 1.0) * cs - beta)
        a0 = (A + 1.0) - (A - 1.0) * cs + beta
        a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cs)
        a2 = (A + 1.0) - (A - 1.0) * cs - beta
    else:
        raise ValueError(f"unsupported filter type: {filter_type}")

    return tuple(value / a0 for value in (b0, b1, b2, a1, a2))


def orfanidis_peak(filter_definition, sample_rate):
    if filter_definition["type"].upper() != "PK":
        raise ValueError("Orfanidis probe currently supports PK filters only")

    frequency = float(filter_definition["frequencyHz"])
    gain_db = float(filter_definition["gainDb"])
    q = float(filter_definition["q"])

    if not (0.0 < frequency < sample_rate * 0.5 and q > 0.0):
        raise ValueError("invalid peaking filter")

    # Cascadable parametric EQ: unity DC reference.
    G0 = 1.0
    G = 10.0 ** (gain_db / 20.0)

    # Geometric-mean bandwidth gain: halfway between reference and peak in dB.
    # Orfanidis discusses this choice because equal/opposite dB boost/cut
    # designs retain inverse symmetry.
    GB = math.sqrt(G)

    omega0 = 2.0 * PI * frequency / sample_rate
    bandwidth_octaves = q_to_octaves(q)

    # Eq. (40): physical rad/sample bandwidth corresponding to an
    # analog/log-symmetric octave width.
    delta_omega = (
        2.0
        * omega0
        * math.sinh((math.log(2.0) / 2.0) * bandwidth_octaves)
    )

    F = abs(G * G - GB * GB)
    G00 = abs(G * G - G0 * G0)
    F00 = abs(GB * GB - G0 * G0)

    if F <= 0.0 or G00 <= 0.0:
        return (1.0, 0.0, 0.0, 0.0, 0.0), 1.0, bandwidth_octaves

    # Eq. (21): choose Nyquist gain to match the corresponding unwarped
    # analog equalizer at fs/2.
    numerator = (
        G0 * G0 * (omega0 * omega0 - PI * PI) ** 2
        + G * G * F00 * PI * PI * delta_omega * delta_omega / F
    )
    denominator = (
        (omega0 * omega0 - PI * PI) ** 2
        + F00 * PI * PI * delta_omega * delta_omega / F
    )
    G1 = math.sqrt(numerator / denominator)

    G01 = abs(G * G - G0 * G1)
    G11 = abs(G * G - G1 * G1)
    F01 = abs(GB * GB - G0 * G1)
    F11 = abs(GB * GB - G1 * G1)

    omega0_prewarped = math.tan(omega0 / 2.0)

    # Eq. (41): octave-bandwidth prewarping approximation recommended in
    # the paper for the prescribed-Nyquist design.
    delta_omega_prewarped = (
        2.0
        * omega0_prewarped
        * math.sinh(
            (omega0 / math.sin(omega0))
            * (math.log(2.0) / 2.0)
            * bandwidth_octaves
        )
    )

    W2 = math.sqrt(G11 / G00) * omega0_prewarped * omega0_prewarped
    C = (
        F11 * delta_omega_prewarped * delta_omega_prewarped
        - 2.0 * W2 * (F01 - math.sqrt(F00 * F11))
    )
    D = 2.0 * W2 * (G01 - math.sqrt(G00 * G11))

    a_radicand = (C + D) / F
    b_radicand = (G * G * C + GB * GB * D) / F

    if a_radicand < -1.0e-12 or b_radicand < -1.0e-12:
        raise ValueError(
            "Orfanidis design produced a negative coefficient radicand"
        )

    A = math.sqrt(max(0.0, a_radicand))
    B = math.sqrt(max(0.0, b_radicand))
    normalizer = 1.0 + W2 + A

    coefficients = (
        (G1 + G0 * W2 + B) / normalizer,
        -2.0 * (G1 - G0 * W2) / normalizer,
        (G1 + G0 * W2 - B) / normalizer,
        -2.0 * (1.0 - W2) / normalizer,
        (1.0 + W2 - A) / normalizer,
    )

    return coefficients, G1, bandwidth_octaves


def response_db(coefficients, sample_rate, frequency):
    b0, b1, b2, a1, a2 = coefficients
    omega = 2.0 * PI * frequency / sample_rate
    z1 = cmath.exp(-1j * omega)
    z2 = z1 * z1
    response = (
        b0 + b1 * z1 + b2 * z2
    ) / (
        1.0 + a1 * z1 + a2 * z2
    )
    return 20.0 * math.log10(abs(response))


def pole_magnitude(coefficients):
    _, _, _, a1, a2 = coefficients
    discriminant = complex(a1 * a1 - 4.0 * a2, 0.0) ** 0.5
    pole1 = (-a1 + discriminant) / 2.0
    pole2 = (-a1 - discriminant) / 2.0
    return max(abs(pole1), abs(pole2))


def find_band_edges(coefficients, sample_rate, center_frequency, target_db):
    lower = max(0.1, center_frequency / 16.0)
    upper = sample_rate * 0.5 * (1.0 - 1.0e-9)
    intervals = 120000

    log_lower = math.log(lower)
    log_step = (math.log(upper) - log_lower) / (intervals - 1)

    previous_frequency = math.exp(log_lower)
    previous_value = (
        response_db(coefficients, sample_rate, previous_frequency) - target_db
    )
    crossings = []

    for index in range(1, intervals):
        frequency = math.exp(log_lower + log_step * index)
        value = response_db(coefficients, sample_rate, frequency) - target_db

        if previous_value == 0.0 or previous_value * value < 0.0:
            left = math.log(previous_frequency)
            right = math.log(frequency)
            left_value = previous_value

            for _ in range(45):
                middle = (left + right) / 2.0
                middle_value = (
                    response_db(
                        coefficients,
                        sample_rate,
                        math.exp(middle),
                    )
                    - target_db
                )

                if left_value * middle_value <= 0.0:
                    right = middle
                else:
                    left = middle
                    left_value = middle_value

            crossings.append(math.exp((left + right) / 2.0))

        previous_frequency = frequency
        previous_value = value

    left_edges = [
        frequency
        for frequency in crossings
        if frequency < center_frequency
    ]
    right_edges = [
        frequency
        for frequency in crossings
        if frequency > center_frequency
    ]

    return (
        max(left_edges) if left_edges else None,
        min(right_edges) if right_edges else None,
    )


def main():
    parser = argparse.ArgumentParser(
        description=(
            "Compare InlineEQ RBJ and Orfanidis prescribed-Nyquist "
            "peaking filters."
        )
    )
    parser.add_argument(
        "preset",
        nargs="?",
        default="presets/DT770-Oratory1990.json",
    )
    args = parser.parse_args()

    preset_path = Path(args.preset)
    preset = json.loads(preset_path.read_text(encoding="utf-8"))
    filters = preset["filters"]

    peak_filters = [
        item for item in filters if item["type"].upper() == "PK"
    ]
    shelf_filters = [
        item
        for item in filters
        if item["type"].upper() in ("LSC", "HSC")
    ]

    print(f"PRESET={preset_path}")
    print(f"PEAK_FILTER_COUNT={len(peak_filters)}")
    print(f"SHELF_FILTER_COUNT={len(shelf_filters)}")
    print("ORFANIDIS_SCOPE=PEAK_ONLY")

    worst_center_error_db = 0.0
    worst_pole_magnitude = 0.0

    for sample_rate in REFERENCE_RATES:
        print(f"SAMPLE_RATE={int(sample_rate)}")

        for filter_definition in peak_filters:
            coefficients, _, _ = orfanidis_peak(
                filter_definition,
                sample_rate,
            )

            center_db = response_db(
                coefficients,
                sample_rate,
                float(filter_definition["frequencyHz"]),
            )
            center_error_db = abs(
                center_db - float(filter_definition["gainDb"])
            )
            worst_center_error_db = max(
                worst_center_error_db,
                center_error_db,
            )

            pole = pole_magnitude(coefficients)
            worst_pole_magnitude = max(worst_pole_magnitude, pole)

            if pole >= 1.0:
                raise RuntimeError(
                    "unstable Orfanidis filter: "
                    f"fs={sample_rate} filter={filter_definition}"
                )

        # Concrete high-frequency case from the canonical DT770 source:
        # PK 10 kHz, -6 dB, Q=1.7. With geometric-mean bandwidth gain,
        # the bandedge level is -3 dB.
        ten_k = next(
            item
            for item in peak_filters
            if abs(float(item["frequencyHz"]) - 10000.0) < 1.0e-9
            and abs(float(item["gainDb"]) + 6.0) < 1.0e-9
        )

        rbj_coefficients = rbj(ten_k, sample_rate)
        orfanidis_coefficients, nyquist_gain, target_bandwidth_octaves = (
            orfanidis_peak(ten_k, sample_rate)
        )

        target_db = float(ten_k["gainDb"]) / 2.0

        rbj_edges = find_band_edges(
            rbj_coefficients,
            sample_rate,
            10000.0,
            target_db,
        )
        orfanidis_edges = find_band_edges(
            orfanidis_coefficients,
            sample_rate,
            10000.0,
            target_db,
        )

        rbj_bandwidth_octaves = math.log(
            rbj_edges[1] / rbj_edges[0],
            2.0,
        )
        orfanidis_bandwidth_octaves = math.log(
            orfanidis_edges[1] / orfanidis_edges[0],
            2.0,
        )

        print(
            "TEN_K_TARGET_BW_OCT="
            f"{target_bandwidth_octaves:.6f}"
        )
        print(
            "TEN_K_RBJ_BW_OCT="
            f"{rbj_bandwidth_octaves:.6f}"
        )
        print(
            "TEN_K_ORFANIDIS_BW_OCT="
            f"{orfanidis_bandwidth_octaves:.6f}"
        )
        print(
            "TEN_K_ORFANIDIS_NYQUIST_DB="
            f"{20.0 * math.log10(nyquist_gain):.6f}"
        )

    print(
        "ORFANIDIS_MAX_CENTER_GAIN_ERROR_DB="
        f"{worst_center_error_db:.12g}"
    )
    print(
        "ORFANIDIS_MAX_POLE_MAGNITUDE="
        f"{worst_pole_magnitude:.12g}"
    )

    if worst_center_error_db >= 1.0e-8:
        raise RuntimeError("Orfanidis center-gain invariant failed")

    if worst_pole_magnitude >= 1.0:
        raise RuntimeError("Orfanidis stability invariant failed")

    print("ORFANIDIS_CENTER_GAIN=PASS")
    print("ORFANIDIS_STABILITY=PASS")
    print("ORFANIDIS_PEAK_PROBE=PASS")


if __name__ == "__main__":
    main()
