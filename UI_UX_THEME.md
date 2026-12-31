# DriveFlow shared UI/UX contract

Each student module is a standalone Qt project. `DriveFlow_App` combines the four modules in one application. All of them share this visual contract and the Oracle schema.

## Theme: Midnight Fleet

- Canvas `#101923`, panel `#192633`, raised panel `#202F3D`, border `#2B3E50`.
- Primary accent `#25B7AE`; hover `#36D0C6`; pressed `#168E88`.
- Main text `#EDF3F8`, secondary text `#A9B8C7`.
- Success `#72D6A1`, warning `#F0C477`, danger `#FF8C82`.
- Typography: Segoe UI, 14 px body; 26–30 px page heading; medium-weight section headings.
- Use 8 px spacing steps, rounded 8 px panels, clear focus borders, alternating data rows, and accessible text labels beside status colors.
- Use a fixed left sidebar for the DriveFlow mark, shared module list, connection state, and connect/disconnect action. Highlight the current module; list modules that are not part of an individual student project as disabled entries.
- Keep navigation, search/filter rows, dialog buttons, empty states, and status badges consistent in every module.

Each standalone project carries a local copy of the stylesheet and applies these same tokens.
