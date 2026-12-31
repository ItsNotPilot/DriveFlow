cmake_minimum_required(VERSION 3.21)
project(DriveFlow LANGUAGES CXX)

# The complete application.
add_subdirectory(DriveFlow_App)

# The same modules as standalone programs, one per student. Each folder can also be opened alone.
add_subdirectory(1_Ibrahim_Trad_Vehicles/1_Ibrahim_Trad_Vehicles)
add_subdirectory(2_Albraa_Berguiga_Customers/2_Albraa_Berguiga_Customers)
add_subdirectory(3_Mawada_Numany_Reservations/3_Mawada_Numany_Reservations)
add_subdirectory(4_Islem_Alaimi_Maintenance/4_Islem_Alaimi_Maintenance)
