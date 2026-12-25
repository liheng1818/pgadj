INSERT INTO pgadj.vertex_model (graph_name,label,label_ids,key_name,properties,columns_,filter_column,filter_value,list_fields)
SELECT 'sfadj',label,ids,'id',keys,cols,CASE WHEN discr='' THEN '' ELSE 'labels' END,discr,
       CASE WHEN label='Person' THEN '{email,speaks}' ELSE '{}' END::text[]
FROM (VALUES
 ('Person','{1}'::int[],'{id,firstName,lastName,gender,birthday,creationDate,locationIP,browserUsed,speaks,email}'::text[],
   '{id,fn,ln,gender,birthday,ts,ip,browser,speaks,email}'::text[],''),
 ('Message','{2,3}','{id,creationDate,content,imageFile,locationIP,browserUsed,language,length}','{id,ts,content,image,ip,browser,lang,length}',''),
 ('Post','{2}','{id,creationDate,content,imageFile,locationIP,browserUsed,language,length}','{id,ts,content,image,ip,browser,lang,length}',''),
 ('Comment','{3}','{id,creationDate,content,locationIP,browserUsed,length}','{id,ts,content,ip,browser,length}',''),
 ('Forum','{4}','{id,title,creationDate}','{id,title,ts}',''),
 ('Place','{5}','{id,name}','{id,name}',''),('Organisation','{6}','{id,name}','{id,name}',''),
 ('City','{5}','{id,name}','{id,name}','city'),('Country','{5}','{id,name}','{id,name}','country'),
 ('Company','{6}','{id,name}','{id,name}','company'),('University','{6}','{id,name}','{id,name}','university'),
 ('Tag','{7}','{id,name}','{id,name}',''),('TagClass','{8}','{id,name}','{id,name}','')
) AS f(label,ids,keys,cols,discr);
INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,property_name,column_name)
SELECT 'sfadj',label,k,src,dst,prop,CASE WHEN prop='' THEN '' ELSE 'ts' END
FROM (VALUES
 ('KNOWS',1,'Person','Person','creationDate'),('HAS_CREATOR',2,'Message','Person',''),
 ('REPLY_OF',3,'Comment','Message',''),('IS_LOCATED_IN',4,'Entity','Place',''),
 ('CONTAINER_OF',5,'Forum','Post',''),('HAS_MODERATOR',6,'Forum','Person',''),
 ('HAS_MEMBER',7,'Forum','Person','creationDate'),('LIKES',8,'Person','Message','creationDate'),
 ('HAS_TAG',9,'Entity','Tag',''),('HAS_INTEREST',10,'Person','Tag',''),
 ('STUDY_AT',11,'Person','University','classYear'),('WORK_AT',12,'Person','Company','workFrom'),
 ('IS_PART_OF',13,'Place','Place',''),('HAS_TYPE',15,'Tag','TagClass',''),
 ('IS_SUBCLASS_OF',16,'TagClass','TagClass','')
) AS m(label,k,src,dst,prop);
INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,logical_type)
VALUES('sfadj','ORG_LOCATION',14,'Organisation','Place','IS_LOCATED_IN');
