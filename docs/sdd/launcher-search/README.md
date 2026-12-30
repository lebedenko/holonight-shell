# Application search

The launcher retains the existing literal tiers and uses the installed Search
target for fuzzy application matches below them. It indexes the eligible catalog
with desktop-file identity, name weight 40, generic name 25, executable 10,
identifier 5, and description and categories 0. Each search builds an unpublished
snapshot. Shared rank becomes an ordinal below the literal tiers. Application
results precede actions. A matching parent supplies all its actions and an
unmatched parent can still supply a literal action match.

A successful selection requires a completed launch, so browsing, filtering and
moving the cursor do not create learning events. The launcher does not store
search history. Builds without the optional provider retain the existing
literal behavior. Verify launcher service and model tests, including literal
priority, `img edtr`, hidden applications, action identity and catalog refresh.
