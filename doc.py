import os

# Create the folder if it doesn't exist
os.makedirs("TestDocs", exist_ok=True)

documents = {
    "doc1.txt": "C++ is a high-performance programming language. It supports multithreading and direct memory control.",
    "doc2.txt": "Multithreading in C++20 is great. Concurrency makes programs fast, but you must avoid race conditions.",
    "doc3.txt": "Python is easier to write than C++, but C++ has better execution latency. Python is used heavily in AI.",
    "doc4.txt": "Java is an object-oriented programming language. It runs on the JVM and features automatic garbage collection.",
    "doc5.txt": "Relational database systems like PostgreSQL use SQL. They rely on primary keys and foreign keys for data integrity.",
    "doc6.txt": "NoSQL databases like MongoDB store data in JSON format. They are highly scalable but sacrifice strict ACID compliance.",
    "doc7.txt": "Linux is an open-source operating system kernel. It is the backbone of most cloud computing infrastructure.",
    "doc8.txt": "Cloud computing platforms like AWS and Azure allow developers to deploy scalable virtual machines and network storage.",
    "doc9.txt": "Machine learning relies on large datasets to train neural networks. Python libraries like TensorFlow dominate this space.",
    "doc10.txt": "Cybersecurity involves protecting networks and data from unauthorized access. Encryption and firewalls are standard tools.",
    "doc11.txt": "Web development consists of frontend technologies like HTML, CSS, and JavaScript, and backend frameworks like Node.js.",
    "doc12.txt": "System design requires balancing latency, throughput, and consistency. C++ is often chosen when high-performance is critical."
}

# Write the files
for filename, content in documents.items():
    filepath = os.path.join("TestDocs", filename)
    with open(filepath, "w") as file:
        file.write(content)

print(f"✅ Successfully generated {len(documents)} test files in the 'TestDocs' folder!")