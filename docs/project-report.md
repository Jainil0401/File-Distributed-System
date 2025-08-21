Distributed File System Project Report
Course: COMP-8567 - Advanced Systems Programming
Authors: Jainil Patel (110190585)
Semester: Summer 2025


Executive Summary
This project implements a distributed file system using socket programming in C, featuring a multi-server architecture that transparently distributes files based on their extensions. The system consists of four servers (S1-S4) and supports multiple concurrent client connections through a command-line interface.
Table of Contents

System Architecture
Implementation Details
Client Interface
Server Components
File Distribution Strategy
Communication Protocol
Key Features
Technical Challenges
Testing and Validation
Conclusion


System Architecture
Overview
The distributed file system follows a hierarchical client-server model with one coordinator server (S1) and three specialized storage servers (S2, S3, S4).
                    ┌─────────────┐
                    │   Client    │
                    │ (s25client) │
                    └──────┬──────┘
                           │ Socket Connection
                           │ Port: 5000
                    ┌──────▼──────┐
                    │     S1      │
                    │ Coordinator │
                    │   Server    │
                    └──┬────┬────┬─┘
                       │    │    │
          ┌────────────┘    │    └────────────┐
          │                 │                 │
    ┌─────▼─────┐    ┌─────▼─────┐    ┌─────▼─────┐
    │    S2     │    │    S3     │    │    S4     │
    │PDF Server │    │TXT Server │    │ZIP Server │
    │Port: 5001 │    │Port: 5002 │    │Port: 5003 │
    └───────────┘    └───────────┘    └───────────┘
File Distribution Model

S1 (Port 5000): Coordinator server, stores .c files locally
S2 (Port 5001): Dedicated PDF file storage server
S3 (Port 5002): Dedicated TXT file storage server
S4 (Port 5003): Dedicated ZIP file storage server


Implementation Details
Core Technologies

Programming Language: C
Communication Protocol: TCP Sockets
Process Management: Fork-based concurrency
File I/O: POSIX file operations
Operating System: Linux/Unix

System Requirements

GCC compiler with POSIX support
Linux/Unix environment
Network socket support
Sufficient disk space for file storage


Client Interface
Command Structure
The client provides an interactive shell (s25client$) supporting five primary commands:
1. uploadf - File Upload
bashuploadf filename1 [filename2] [filename3] destination_path
Purpose: Upload 1-3 files to the distributed system
Example: uploadf sample.c test.txt ~S1/project/
2. downlf - File Download
bashdownlf ~S1/path/filename1 [~S1/path/filename2]
Purpose: Download 1-2 files from the system
Example: downlf ~S1/project/sample.c ~S1/docs/readme.txt
3. removef - File Deletion
bashremovef ~S1/path/filename1 [~S1/path/filename2]
Purpose: Remove 1-2 files from the system
Example: removef ~S1/project/old_file.pdf
4. downltar - Archive Download
bashdownltar .c|.pdf|.txt
Purpose: Download tar archive of all files of specified type
Example: downltar .pdf (creates and downloads pdf.tar)
5. dispfnames - Directory Listing
bashdispfnames ~S1/path
Purpose: Display all files in specified directory across all servers
Example: dispfnames ~S1/project
Client Features

Input Validation: Comprehensive command syntax checking
Error Handling: Clear error messages for invalid operations
Interactive Shell: Continuous command processing until 'quit'
File Verification: Pre-upload file existence checking
Progress Feedback: Real-time upload/download status updates


Server Components
S1 - Main Coordinator Server
Responsibilities:

Client connection management and request routing
Local storage of .c files
File distribution to specialized servers
Request aggregation for directory listings
Process forking for concurrent client handling

Key Functions:

prcclient(): Main client request processor
connectToServer(): Establish connections to storage servers
sendFileToServer(): Forward files to appropriate servers
requestFileFromServer(): Retrieve files from storage servers

S2 - PDF Storage Server
Responsibilities:

Dedicated PDF file storage and retrieval
Directory structure maintenance for PDF files
Tar archive creation for PDF collections
File deletion operations

S3 - TXT Storage Server
Responsibilities:

Dedicated text file storage and retrieval
Directory structure maintenance for TXT files
Tar archive creation for text collections
File deletion operations

S4 - ZIP Storage Server
Responsibilities:

Dedicated ZIP file storage and retrieval
Directory structure maintenance for ZIP files
Tar archive creation for ZIP collections
File deletion operations


File Distribution Strategy
Automatic Classification
Files are automatically distributed based on extensions:
ExtensionTarget ServerStorage Path.cS1 (Local)~/S1/path.pdfS2~/S2/path.txtS3~/S3/path.zipS4~/S4/path
Transparency Layer

Clients interact only with S1, unaware of the distributed nature
Path translation: ~S1/folder → ~/S{n}/folder based on file type
Seamless file routing without client-side complexity


Communication Protocol
Message Format
The system uses a structured communication protocol:

Command Phase: Command string transmission
Parameter Phase: File count, paths, and metadata
Data Phase: Binary file content transfer
Response Phase: Status confirmation

Synchronization Mechanisms

Sleep Delays: Strategic delays to ensure proper message ordering
Null Termination: String parameters use null-terminated format
Size Prefixing: File transfers include size information
Error Handling: Graceful degradation on connection failures

Socket Management

Connection Pooling: Efficient server-to-server connections
Fork-based Concurrency: Multiple simultaneous client support
Resource Cleanup: Proper socket closure and process termination


Key Features
1. Distributed Architecture

Scalability: Specialized servers for different file types
Load Distribution: Balanced storage across multiple servers
Fault Isolation: Server-specific failures don't affect others

2. Transparent Operation

Client Abstraction: Unified interface regardless of file location
Automatic Routing: Files directed to appropriate servers automatically
Path Virtualization: Virtual path structure hides distribution complexity

3. Concurrent Processing

Multi-client Support: Fork-based process handling
Non-blocking Operations: Parallel request processing
Resource Management: Proper cleanup and zombie process prevention

4. Comprehensive File Operations

Upload/Download: Bidirectional file transfer capability
Batch Operations: Multiple file handling in single commands
Archive Support: Tar file creation and transfer
Directory Services: Cross-server file listing


Technical Challenges
1. Inter-server Communication
Challenge: Reliable communication between S1 and storage servers
Solution: Robust error handling, connection retry mechanisms, and structured protocols
2. Data Synchronization
Challenge: Ensuring data consistency across distributed storage
Solution: Atomic operations, proper file locking, and transaction-like semantics
3. Concurrent Access
Challenge: Multiple clients accessing the same resources simultaneously
Solution: Process isolation through forking, proper resource cleanup
4. Path Management
Challenge: Translating virtual paths to physical server locations
Solution: Systematic path translation algorithms and consistent naming conventions
5. Error Recovery
Challenge: Handling partial uploads, network failures, and server downtime
Solution: Comprehensive error detection, cleanup procedures, and user feedback

Testing and Validation
Test Categories
1. Functional Testing

Single File Operations: Upload, download, delete individual files
Batch Operations: Multiple file handling capabilities
Archive Operations: Tar file creation and retrieval
Directory Listing: Cross-server file enumeration

2. Stress Testing

Concurrent Clients: Multiple simultaneous client connections
Large Files: Handling files of various sizes
High Volume: Rapid successive operations

3. Error Testing

Network Failures: Server disconnection scenarios
Invalid Input: Malformed commands and parameters
Resource Limits: Disk space and memory constraints
Permission Issues: File access rights validation

4. Integration Testing

Server Coordination: S1 interaction with storage servers
Data Consistency: File integrity across operations
Path Resolution: Virtual to physical path mapping


Performance Characteristics
Metrics

Throughput: Files processed per second
Latency: Response time for individual operations
Scalability: Performance under increasing load
Resource Utilization: Memory and CPU usage patterns

Optimizations

Buffer Management: Efficient data transfer buffering (4KB chunks)
Connection Reuse: Persistent server-to-server connections
Process Management: Efficient fork/cleanup cycles
I/O Optimization: Streaming file transfers for large files


Future Enhancements
Potential Improvements

Replication: File redundancy across multiple servers
Load Balancing: Dynamic server selection based on load
Security: Authentication, encryption, and access control
Monitoring: System health monitoring and logging
Configuration: Runtime configurable server parameters
Compression: Automatic file compression for storage efficiency

Scalability Extensions

Additional File Types: Support for more specialized file types
Geographic Distribution: Multi-location server deployment
Database Integration: Metadata storage in databases
Web Interface: HTTP-based client interface
RESTful API: Standard API for third-party integration


Conclusion
The distributed file system successfully demonstrates the principles of distributed computing through socket programming. The implementation achieves the core objectives of transparent file distribution, concurrent client support, and comprehensive file operations while maintaining system reliability and performance.
Key Achievements

Complete Implementation: All required features fully functional
Robust Architecture: Scalable and maintainable design
Error Resilience: Comprehensive error handling and recovery
User Experience: Intuitive command interface with clear feedback
Code Quality: Well-documented, commented, and structured code

Learning Outcomes
This project provided extensive experience in:

Systems Programming: Low-level socket programming and process management
Distributed Systems: Multi-server coordination and data consistency
Network Programming: TCP communication protocols and synchronization
File Systems: Storage management and directory operations
Concurrent Programming: Multi-process handling and resource management

The implementation successfully meets all specified requirements while providing a solid foundation for future enhancements and scalability improvements.

Technical Specifications
Development Environment

OS: Linux Ubuntu/CentOS
Compiler: GCC 9.0+
Libraries: POSIX Socket API, Standard C Library
Tools: Make, Git, Text editors

File Structure
Project Files:
├── s1.c         (2,089 lines) - Main coordinator server
├── s2.c         (447 lines)   - PDF storage server  
├── s3.c         (449 lines)   - TXT storage server
├── s4.c         (447 lines)   - ZIP storage server
└── s25client.c  (823 lines)   - Client application

Total: 4,255 lines of code
Compilation Instructions
bashgcc -o s1 s1.c
gcc -o s2 s2.c  
gcc -o s3 s3.c
gcc -o s4 s4.c
gcc -o s25client s25client.c
Execution Order

Start storage servers: ./s2, ./s3, ./s4
Start coordinator: ./s1
Run client: ./s25client


This report documents the complete implementation of a distributed file system as part of COMP-8567 coursework, demonstrating advanced systems programming concepts and distributed computing principles.