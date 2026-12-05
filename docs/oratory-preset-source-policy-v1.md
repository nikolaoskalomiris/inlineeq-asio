# Oratory1990 preset-source policy v1

Status: **catalog automation feasible; redistribution not authorized by current evidence**

Date: 2026-12-05

## Technical discovery

The public Reddit wiki exposes a machine-readable JSON endpoint:

~~~text
https://www.reddit.com/r/oratory1990/wiki/index/list_of_presets.json
~~~

Its `content_md` contains a Markdown table with brand, model, target,
comments and the current source PDF link.

Therefore the owner does not need to download hundreds of presets manually in
order to build a searchable local catalog.

## Legal/distribution boundary

The current Oratory1990 preset-list page explicitly states:

~~~text
Unlicensed commercial use is prohibited.
~~~

This repository does not currently contain explicit permission from Oratory1990
to redistribute the complete PDF/preset collection inside InlineEQ.

Consequently:

- do not vendor the full PDF collection into the repository;
- do not ship a copied full preset library inside the installer without
  permission/terms that allow the intended distribution;
- do not represent AutoEq-generated profiles as Oratory1990's hand-created
  presets.

## Safe first implementation

Provide a local catalog/import workflow:

1. fetch the current Reddit catalog metadata on explicit user action;
2. present/search brand/model/target/comment metadata;
3. link to or download a selected original PDF from its source URL for the
   user's local use;
4. import a user-selected/source PDF into an InlineEQ preset only after
   validating the extracted table;
5. record source URL/date/target and source preamp separately from any InlineEQ
   safety recommendation.

The installer does not need to bundle the remote preset database.

This also avoids shipping a stale snapshot when Oratory updates a preset.

## AutoEq distinction

AutoEq is valuable for measurements and automatically generated compensation,
but its generated profiles are not a substitute for Oratory1990's hand-created
PDF presets when exact source fidelity is required.

Any future AutoEq integration must be named and sourced separately.

## Cache/source behavior

Any downloaded PDFs/catalog snapshots are user-owned cache data under a
per-user application-data directory, not Program Files release payload.

The application should retain enough provenance to refresh or remove stale
catalog entries without treating remote content as installer-owned files.

## Future redistribution

If explicit redistribution permission is obtained, a packaged curated library
may be reconsidered. Until then, source-link/import behavior is the release-safe
path.
