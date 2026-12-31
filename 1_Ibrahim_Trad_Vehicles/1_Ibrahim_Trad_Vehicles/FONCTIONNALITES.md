# Ibrahim Trad — Vehicles and Fleet

- Create and edit vehicle profiles with registration, make, model, category, year, daily rate, mileage, fuel, transmission, seats, condition, and notes.
- Search registration, make, and model; filter category, condition, active/archive state, fuel, transmission, year, seats, and daily rate; sort one column by its header or up to three fields with **Sort by...**.
- Show fleet totals, operational vehicles, and vehicles in service or out of service.
- Check date availability against blocking reservations and maintenance using half-open rental windows `[start, end)`.
- View reservation, maintenance, and incident history for a selected vehicle.
- Delete a vehicle that has no history; archive one that has. The app says which will happen before you confirm. Archived vehicles leave the active list and can be restored from the Archived filter.
- Export the current fleet view to PDF.
- Handle an empty fleet with a clear prompt to add the first vehicle.
- Show the full shared DriveFlow module list in a left sidebar; modules outside this individual project remain visible but disabled.
- Connect to Oracle at startup, show a success notice after a successful connection, and provide a sidebar connect/disconnect control.
- Automatically generate a vehicle dossier PDF and a separate scannable QR PNG after a new vehicle is saved. They can be recreated for any vehicle with **Dossier & QR**. The QR code holds only an opaque vehicle reference. Files are stored under Desktop/DriveFlow/Vehicle Dossiers.
- Show the QR code of the selected vehicle beside the list and in the edit form, and save it as an image.
- Show input errors under the field concerned, including an already used registration; a rejected entry never closes the form.
